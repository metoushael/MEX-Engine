#pragma once
#include <filesystem>
#include <future>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
class JobScheduler;
namespace mex::io {

struct ImportOptions { std::unordered_map<std::string,std::string> values; };
struct ImportResult { bool success=false; std::filesystem::path output; std::string error; std::unordered_map<std::string,std::string> metadata; };
class ResourceImporter {
public:
    virtual ~ResourceImporter()=default;
    virtual std::string name() const=0;
    virtual bool supports(const std::filesystem::path &source) const=0;
    virtual ImportResult import_resource(const std::filesystem::path &source,const std::filesystem::path &destination,const ImportOptions &options)=0;
};
class ImportRegistry {
public:
    bool register_importer(std::shared_ptr<ResourceImporter> importer);
    std::shared_ptr<ResourceImporter> find(const std::filesystem::path &source) const;
    std::vector<std::string> importer_names() const;
private: std::vector<std::shared_ptr<ResourceImporter>> importers;
};
class ImportPipeline {
public:
    explicit ImportPipeline(const ImportRegistry &registry): registry(registry) {}
    ImportResult run(const std::filesystem::path &source,const std::filesystem::path &destination,const ImportOptions &options={}) const;
    // Captures the selected importer and all arguments so the pipeline object may
    // go out of scope while the CPU/file work continues on the shared job pool.
    std::future<ImportResult> run_async(::JobScheduler &scheduler,
            std::filesystem::path source, std::filesystem::path destination,
            ImportOptions options={}) const;
private: const ImportRegistry &registry;
};
} // namespace mex::io
