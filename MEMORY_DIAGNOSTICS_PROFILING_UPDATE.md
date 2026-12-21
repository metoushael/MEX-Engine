# Memory, diagnostics and profiling update

## Added
- core/diagnostics/error_codes.h, error_macros.h, assertion.h
- core/memory/memory.h/.cpp: stable facade over the existing MemoryManager
- core/memory/allocator.h/.cpp: Allocator interface and DefaultAllocator backed by MemoryManager
- core/profiling/profile_scope.h/.cpp: compatibility include for the ProfileScope already implemented in profiler.h
- core/profiling/cpu_profiler.h/.cpp: thread-safe CPU timing samples and scoped instrumentation

## Existing systems retained
- memory_manager.h/.cpp
- arena_allocator.h/.cpp
- pool_allocator.h/.cpp
- temporary_allocator.h/.cpp
- allocation_tracker.h/.cpp
- profiler.h/.cpp

## Build check
The 10 relevant translation units (new files plus existing memory/profiling implementation files) compiled individually with GCC in C++20 mode. This is a translation-unit compile check, not a full project CMake/MSVC build or runtime test.

## Integration note
The project CMake uses recursive source discovery, so the new .cpp files are picked up by the existing source glob. No duplicate MemoryManager or ProfileScope implementation was introduced.
