// Process::Channel : programme externe gardé ouvert, échanges ligne par ligne.
#include "process.h"

#if defined(_WIN32)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <string>

namespace {

std::wstring _channel_widen(const String &p_text) {
	if (p_text.empty()) {
		return std::wstring();
	}
	const int length = MultiByteToWideChar(CP_UTF8, 0, p_text.data(), (int)p_text.size(), nullptr, 0);
	std::wstring wide((size_t)length, L'\0');
	MultiByteToWideChar(CP_UTF8, 0, p_text.data(), (int)p_text.size(), wide.data(), length);
	return wide;
}

// Mêmes règles que Process::run (CommandLineToArgvW).
void _channel_append_argument(const std::wstring &p_argument, std::wstring &r_line) {
	if (!r_line.empty()) {
		r_line += L' ';
	}
	if (!p_argument.empty() && p_argument.find_first_of(L" \t\n\v\"") == std::wstring::npos) {
		r_line += p_argument;
		return;
	}
	r_line += L'"';
	for (size_t i = 0;; i++) {
		size_t backslashes = 0;
		while (i < p_argument.size() && p_argument[i] == L'\\') {
			i++;
			backslashes++;
		}
		if (i == p_argument.size()) {
			r_line.append(backslashes * 2, L'\\');
			break;
		}
		if (p_argument[i] == L'"') {
			r_line.append(backslashes * 2 + 1, L'\\');
		} else {
			r_line.append(backslashes, L'\\');
		}
		r_line += p_argument[i];
	}
	r_line += L'"';
}

std::atomic<unsigned> channel_counter{ 0 };

} // namespace

struct Process::Channel::Data {
	HANDLE process = nullptr;
	HANDLE to_child = nullptr; // écriture vers l'entrée du programme
	HANDLE from_child = nullptr; // lecture de sa sortie, en mode asynchrone (pour le délai)
	HANDLE event = nullptr;
	OVERLAPPED overlapped = {};
	bool pending = false; // une lecture est en cours
	char chunk[4096];
};

bool Process::Channel::start(const String &p_program, const std::vector<String> &p_arguments, const String &p_working_dir, const String &p_error_file) {
	stop();
	SECURITY_ATTRIBUTES inherit = {};
	inherit.nLength = sizeof(inherit);
	inherit.bInheritHandle = TRUE;

	// Entrée du programme : un tube ordinaire. Sa sortie : un tube nommé, pour que MEX puisse
	// la lire avec un délai (un tube anonyme ne sait attendre que sans limite).
	HANDLE in_read = nullptr, in_write = nullptr;
	if (!CreatePipe(&in_read, &in_write, &inherit, 1 << 16)) {
		return false;
	}
	SetHandleInformation(in_write, HANDLE_FLAG_INHERIT, 0);
	const std::wstring pipe_name = L"\\\\.\\pipe\\mex-pont-" + std::to_wstring(GetCurrentProcessId()) + L"-" + std::to_wstring(channel_counter.fetch_add(1));
	HANDLE out_read = CreateNamedPipeW(pipe_name.c_str(), PIPE_ACCESS_INBOUND | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE, PIPE_TYPE_BYTE | PIPE_WAIT, 1, 1 << 16, 1 << 16, 0, nullptr);
	if (out_read == INVALID_HANDLE_VALUE) {
		CloseHandle(in_read);
		CloseHandle(in_write);
		return false;
	}
	HANDLE out_write = CreateFileW(pipe_name.c_str(), GENERIC_WRITE, 0, &inherit, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (out_write == INVALID_HANDLE_VALUE) {
		CloseHandle(in_read);
		CloseHandle(in_write);
		CloseHandle(out_read);
		return false;
	}
	HANDLE error_write = nullptr;
	if (!p_error_file.empty()) {
		error_write = CreateFileW(_channel_widen(p_error_file).c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (error_write == INVALID_HANDLE_VALUE) {
			error_write = nullptr;
		}
	}

	std::wstring line;
	_channel_append_argument(_channel_widen(p_program), line);
	for (const String &argument : p_arguments) {
		_channel_append_argument(_channel_widen(argument), line);
	}
	STARTUPINFOW startup = {};
	startup.cb = sizeof(startup);
	startup.dwFlags = STARTF_USESTDHANDLES;
	startup.hStdInput = in_read;
	startup.hStdOutput = out_write;
	startup.hStdError = error_write ? error_write : GetStdHandle(STD_ERROR_HANDLE);
	PROCESS_INFORMATION info = {};
	const std::wstring directory = _channel_widen(p_working_dir);
	const BOOL started = CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, directory.empty() ? nullptr : directory.c_str(), &startup, &info);
	CloseHandle(in_read);
	CloseHandle(out_write);
	if (error_write) {
		CloseHandle(error_write);
	}
	if (!started) {
		CloseHandle(in_write);
		CloseHandle(out_read);
		return false;
	}
	CloseHandle(info.hThread);
	data = new Data;
	data->process = info.hProcess;
	data->to_child = in_write;
	data->from_child = out_read;
	data->event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
	buffer.clear();
	closed = false;
	return true;
}

bool Process::Channel::write_line(const String &p_line) {
	if (closed || !data) {
		return false;
	}
	String text = p_line;
	text += '\n';
	size_t sent = 0;
	while (sent < text.size()) {
		DWORD written = 0;
		if (!WriteFile(data->to_child, text.data() + sent, (DWORD)(text.size() - sent), &written, nullptr) || written == 0) {
			closed = true;
			return false;
		}
		sent += written;
	}
	return true;
}

bool Process::Channel::_fill(int p_timeout_ms) {
	if (closed || !data) {
		return false;
	}
	DWORD received = 0;
	if (!data->pending) {
		data->overlapped = OVERLAPPED();
		data->overlapped.hEvent = data->event;
		ResetEvent(data->event);
		if (ReadFile(data->from_child, data->chunk, sizeof(data->chunk), &received, &data->overlapped)) {
			if (received == 0) {
				closed = true;
				return false;
			}
			buffer.append(data->chunk, received);
			return true;
		}
		if (GetLastError() != ERROR_IO_PENDING) {
			closed = true; // tube rompu : le programme s'est arrêté
			return false;
		}
		data->pending = true;
	}
	if (WaitForSingleObject(data->event, p_timeout_ms < 0 ? INFINITE : (DWORD)p_timeout_ms) != WAIT_OBJECT_0) {
		return false; // délai : la lecture reste en cours pour le prochain appel
	}
	data->pending = false;
	if (!GetOverlappedResult(data->from_child, &data->overlapped, &received, FALSE) || received == 0) {
		closed = true;
		return false;
	}
	buffer.append(data->chunk, received);
	return true;
}

void Process::Channel::stop() {
	if (!data) {
		closed = true;
		return;
	}
	if (data->pending) {
		CancelIo(data->from_child);
	}
	CloseHandle(data->to_child);
	if (WaitForSingleObject(data->process, 300) != WAIT_OBJECT_0) {
		TerminateProcess(data->process, 1);
		WaitForSingleObject(data->process, 1000);
	}
	CloseHandle(data->from_child);
	CloseHandle(data->event);
	CloseHandle(data->process);
	delete data;
	data = nullptr;
	closed = true;
}

#else

#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

struct Process::Channel::Data {
	pid_t pid = -1;
	int to_child = -1;
	int from_child = -1;
};

bool Process::Channel::start(const String &p_program, const std::vector<String> &p_arguments, const String &p_working_dir, const String &p_error_file) {
	stop();
#ifdef __EMSCRIPTEN__
	(void)p_program;
	(void)p_arguments;
	(void)p_working_dir;
	(void)p_error_file;
	return false; // pas de programmes externes dans un navigateur
#else
	int in_pipe[2], out_pipe[2], status_pipe[2];
	if (pipe(in_pipe) != 0) {
		return false;
	}
	if (pipe(out_pipe) != 0) {
		close(in_pipe[0]);
		close(in_pipe[1]);
		return false;
	}
	if (pipe(status_pipe) != 0) {
		for (int fd : { in_pipe[0], in_pipe[1], out_pipe[0], out_pipe[1] }) {
			close(fd);
		}
		return false;
	}
	// Ce tube se ferme tout seul si exec réussit ; sinon l'enfant y écrit errno.
	fcntl(status_pipe[1], F_SETFD, FD_CLOEXEC);
	// Les extrémités gardées par MEX ne passent pas aux autres programmes lancés ensuite.
	fcntl(in_pipe[1], F_SETFD, FD_CLOEXEC);
	fcntl(out_pipe[0], F_SETFD, FD_CLOEXEC);
	// Écrire vers un programme arrêté doit rendre une erreur, pas tuer le jeu.
	signal(SIGPIPE, SIG_IGN);

	std::vector<char *> argv;
	argv.push_back(const_cast<char *>(p_program.c_str()));
	for (const String &argument : p_arguments) {
		argv.push_back(const_cast<char *>(argument.c_str()));
	}
	argv.push_back(nullptr);

	const pid_t pid = fork();
	if (pid < 0) {
		for (int fd : { in_pipe[0], in_pipe[1], out_pipe[0], out_pipe[1], status_pipe[0], status_pipe[1] }) {
			close(fd);
		}
		return false;
	}
	if (pid == 0) {
		dup2(in_pipe[0], STDIN_FILENO);
		dup2(out_pipe[1], STDOUT_FILENO);
		if (!p_error_file.empty()) {
			const int error_fd = open(p_error_file.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
			if (error_fd >= 0) {
				dup2(error_fd, STDERR_FILENO);
				close(error_fd);
			}
		}
		for (int fd : { in_pipe[0], in_pipe[1], out_pipe[0], out_pipe[1], status_pipe[0] }) {
			close(fd);
		}
		if (p_working_dir.empty() || chdir(p_working_dir.c_str()) == 0) {
			execvp(argv[0], argv.data());
		}
		const int error = errno;
		const ssize_t ignored = write(status_pipe[1], &error, sizeof(error));
		(void)ignored;
		_exit(127);
	}
	close(in_pipe[0]);
	close(out_pipe[1]);
	close(status_pipe[1]);
	int exec_error = 0;
	const bool exec_failed = read(status_pipe[0], &exec_error, sizeof(exec_error)) == (ssize_t)sizeof(exec_error);
	close(status_pipe[0]);
	if (exec_failed) {
		close(in_pipe[1]);
		close(out_pipe[0]);
		int status = 0;
		waitpid(pid, &status, 0);
		return false;
	}
	data = new Data;
	data->pid = pid;
	data->to_child = in_pipe[1];
	data->from_child = out_pipe[0];
	buffer.clear();
	closed = false;
	return true;
#endif
}

bool Process::Channel::write_line(const String &p_line) {
	if (closed || !data) {
		return false;
	}
	String text = p_line;
	text += '\n';
	size_t sent = 0;
	while (sent < text.size()) {
		const ssize_t written = write(data->to_child, text.data() + sent, text.size() - sent);
		if (written < 0 && errno == EINTR) {
			continue;
		}
		if (written <= 0) {
			closed = true;
			return false;
		}
		sent += (size_t)written;
	}
	return true;
}

bool Process::Channel::_fill(int p_timeout_ms) {
	if (closed || !data) {
		return false;
	}
	struct pollfd watch = {};
	watch.fd = data->from_child;
	watch.events = POLLIN;
	int ready;
	do {
		ready = poll(&watch, 1, p_timeout_ms);
	} while (ready < 0 && errno == EINTR);
	if (ready <= 0) {
		return false;
	}
	char chunk[4096];
	ssize_t received;
	do {
		received = read(data->from_child, chunk, sizeof(chunk));
	} while (received < 0 && errno == EINTR);
	if (received <= 0) {
		closed = true;
		return false;
	}
	buffer.append(chunk, (size_t)received);
	return true;
}

void Process::Channel::stop() {
	if (!data) {
		closed = true;
		return;
	}
	close(data->to_child);
	// Un instant pour finir proprement, puis l'arrêt forcé.
	int status = 0;
	bool ended = false;
	for (int i = 0; i < 30 && !ended; i++) {
		ended = waitpid(data->pid, &status, WNOHANG) == data->pid;
		if (!ended) {
			usleep(10000);
		}
	}
	if (!ended) {
		kill(data->pid, SIGKILL);
		waitpid(data->pid, &status, 0);
	}
	close(data->from_child);
	delete data;
	data = nullptr;
	closed = true;
}

#endif

bool Process::Channel::read_line(String &r_line, int p_timeout_ms) {
	while (true) {
		const size_t end = buffer.find('\n');
		if (end != String::npos) {
			size_t length = end;
			if (length > 0 && buffer[length - 1] == '\r') {
				length--; // un programme Windows en mode texte écrit \r\n
			}
			r_line = buffer.substr(0, length);
			buffer.erase(0, end + 1);
			return true;
		}
		if (!_fill(p_timeout_ms)) {
			return false;
		}
	}
}
