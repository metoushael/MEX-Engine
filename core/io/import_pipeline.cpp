#include "import_pipeline.h"
#include "core/io/json.h"
#include "core/jobs/job_scheduler.h"
#include <algorithm>
#include <atomic>
#include <exception>
#include <fstream>
namespace mex::io {
namespace {
bool write_import_metadata(const std::filesystem::path &source, const std::filesystem::path &destination,
		const ResourceImporter &importer, const ImportOptions &options, const ImportResult &result, std::string &error) {
	Dictionary document;
	document[Variant("version")] = Variant(1);
	document[Variant("importer")] = Variant(importer.name());
	document[Variant("source")] = Variant(source.filename().generic_string());
	Dictionary option_values;
	for (const auto &entry : options.values) {
		option_values[Variant(entry.first)] = Variant(entry.second);
	}
	document[Variant("options")] = Variant(option_values);
	Dictionary imported_metadata;
	for (const auto &entry : result.metadata) {
		imported_metadata[Variant(entry.first)] = Variant(entry.second);
	}
	document[Variant("metadata")] = Variant(imported_metadata);
	const String text = JSON::stringify(Variant(document), "\t");
	std::filesystem::path metadata_path = destination;
	metadata_path += ".meximport";
	static std::atomic_uint64_t temporary_id{0};
	std::filesystem::path temporary_path = metadata_path;
	temporary_path += ".tmp." + std::to_string(temporary_id.fetch_add(1, std::memory_order_relaxed));
	{
		std::ofstream file(temporary_path, std::ios::binary | std::ios::trunc);
		if (!file) {
			error = "Impossible de créer les métadonnées d'import";
			return false;
		}
		file.write(text.data(), static_cast<std::streamsize>(text.size()));
		file.flush();
		if (!file) {
			error = "Écriture des métadonnées d'import interrompue";
			file.close();
			std::error_code ignored;
			std::filesystem::remove(temporary_path, ignored);
			return false;
		}
	}
	std::error_code ec;
	std::filesystem::rename(temporary_path, metadata_path, ec);
	if (ec && std::filesystem::exists(metadata_path)) {
		// Windows ne remplace pas une destination existante via rename.
		std::error_code remove_error;
		std::filesystem::remove(metadata_path, remove_error);
		if (!remove_error) {
			ec.clear();
			std::filesystem::rename(temporary_path, metadata_path, ec);
		}
	}
	if (ec) {
		error = "Impossible d'installer les métadonnées d'import: " + ec.message();
		std::error_code ignored;
		std::filesystem::remove(temporary_path, ignored);
		return false;
	}
	return true;
}
}
bool ImportRegistry::register_importer(std::shared_ptr<ResourceImporter> p){if(!p||p->name().empty())return false;for(const auto &i:importers)if(i->name()==p->name())return false;importers.push_back(std::move(p));return true;}
std::shared_ptr<ResourceImporter> ImportRegistry::find(const std::filesystem::path &p)const{for(const auto &i:importers)if(i->supports(p))return i;return {};}
std::vector<std::string> ImportRegistry::importer_names()const{std::vector<std::string> n;for(const auto&i:importers)n.push_back(i->name());return n;}
ImportResult ImportPipeline::run(const std::filesystem::path &src,const std::filesystem::path &dst,const ImportOptions &opts)const{
 if(src.empty()||dst.empty())return {false,{},"Source ou destination vide",{}};
 std::error_code ec;if(!std::filesystem::is_regular_file(src,ec)||ec)return {false,{},"Fichier source introuvable ou inaccessible",{}};
 auto importer=registry.find(src);if(!importer)return {false,{},"Aucun importeur ne prend en charge cette extension",{}};
 const auto source = std::filesystem::weakly_canonical(src, ec);
 if (ec) return {false, {}, "Impossible de résoudre le fichier source: " + ec.message(), {}};
 ec.clear();
 const auto destination = std::filesystem::weakly_canonical(dst, ec);
 if (!ec && source == destination) return {false, {}, "La destination ne peut pas être le fichier source", {}};
 ec.clear();
 auto parent=dst.parent_path();if(!parent.empty()){std::filesystem::create_directories(parent,ec);if(ec)return {false,{},"Impossible de créer le dossier de destination",{}};}
 try {
  ImportResult result = importer->import_resource(src,dst,opts);
  if (!result.success) return result;
  if (!write_import_metadata(src, dst, *importer, opts, result, result.error)) {
   result.success = false;
   return result;
  }
  return result;
 } catch (const std::exception &error) {
  return {false, {}, std::string("L'importeur a échoué: ") + error.what(), {}};
 } catch (...) {
  return {false, {}, "L'importeur a échoué avec une erreur inconnue", {}};
 }
}

std::future<ImportResult> ImportPipeline::run_async(::JobScheduler &scheduler,
        std::filesystem::path source, std::filesystem::path destination, ImportOptions options) const {
 auto importer = registry.find(source);
 if (!importer) {
  return scheduler.submit([]() {
   return ImportResult{false, {}, "Aucun importeur ne prend en charge cette extension", {}};
  });
 }
 return scheduler.submit([importer = std::move(importer), source = std::move(source),
         destination = std::move(destination), options = std::move(options)]() mutable {
  ImportRegistry snapshot;
  snapshot.register_importer(std::move(importer));
  return ImportPipeline(snapshot).run(source, destination, options);
 });
}
} // namespace mex::io
