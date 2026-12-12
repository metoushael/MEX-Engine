#include "core/io/import_pipeline.h"
#include "core/io/json.h"
#include "core/jobs/job_scheduler.h"
#include <cassert>
#include <stdexcept>
#include <fstream>
#include <iterator>
struct CopyImporter final : mex::io::ResourceImporter {
 std::string name()const override{return "copy-test";}
 bool supports(const std::filesystem::path&p)const override{return p.extension()==".testasset";}
 mex::io::ImportResult import_resource(const std::filesystem::path&s,const std::filesystem::path&d,const mex::io::ImportOptions&)override{std::error_code e;std::filesystem::copy_file(s,d,std::filesystem::copy_options::overwrite_existing,e);return {!e,d,e?e.message():"",{}};}
};
struct ThrowingImporter final : mex::io::ResourceImporter {
 std::string name()const override{return "throw-test";}
 bool supports(const std::filesystem::path&p)const override{return p.extension()==".throwasset";}
 mex::io::ImportResult import_resource(const std::filesystem::path&,const std::filesystem::path&,const mex::io::ImportOptions&)override{throw std::runtime_error("expected failure");}
};
int main(){
 auto dir=std::filesystem::temp_directory_path()/"mex_import_pipeline_test";
 std::filesystem::create_directories(dir);
 auto src=dir/"a.testasset",dst=dir/"out"/"a.bin";
 {std::ofstream f(src);f<<"asset";}
 mex::io::ImportRegistry r;
 assert(r.register_importer(std::make_shared<CopyImporter>()));
 assert(!r.register_importer(std::make_shared<CopyImporter>()));
 mex::io::ImportPipeline p(r);
 auto result=p.run(src,dst);
 assert(result.success&&std::filesystem::exists(dst));
 auto metadata_file=dst;metadata_file += ".meximport";
 assert(std::filesystem::exists(metadata_file));
 std::ifstream metadata_stream(metadata_file,std::ios::binary);
 std::string metadata_text((std::istreambuf_iterator<char>(metadata_stream)),std::istreambuf_iterator<char>());
 Variant metadata_value;std::string metadata_error;
 assert(JSON::parse(metadata_text,metadata_value,&metadata_error));
 const Dictionary metadata=metadata_value.as_dictionary();
 assert(metadata[Variant("importer")].as_string()=="copy-test");
 assert(metadata[Variant("version")].as_int()==1);
 const Dictionary imported_options=metadata[Variant("options")].as_dictionary();
 assert(imported_options[Variant("quality")].as_string().empty());
 auto same_path=p.run(src,src);
 assert(!same_path.success&&same_path.error.find("fichier source")!=std::string::npos);
 mex::io::ImportRegistry throwing_registry;
 assert(throwing_registry.register_importer(std::make_shared<ThrowingImporter>()));
 auto throwing_src=dir/"a.throwasset";
 {std::ofstream f(throwing_src);f<<"asset";}
 auto throwing_result=mex::io::ImportPipeline(throwing_registry).run(throwing_src,dir/"throw.bin");
 assert(!throwing_result.success&&throwing_result.error.find("expected failure")!=std::string::npos);

 JobScheduler scheduler(1);
 auto async_src=dir/"async.testasset",async_dst=dir/"async-out"/"asset.bin";
 {std::ofstream f(async_src);f<<"background asset";}
 mex::io::ImportOptions options;options.values["quality"]="high";
 auto async_result=p.run_async(scheduler,async_src,async_dst,options).get();
 assert(async_result.success&&std::filesystem::exists(async_dst));
 auto async_metadata=async_dst;async_metadata += ".meximport";
 assert(std::filesystem::exists(async_metadata));
 std::ifstream async_metadata_stream(async_metadata,std::ios::binary);
 std::string async_metadata_text((std::istreambuf_iterator<char>(async_metadata_stream)),std::istreambuf_iterator<char>());
 Variant async_metadata_value;
 assert(JSON::parse(async_metadata_text,async_metadata_value));
 const Dictionary async_document=async_metadata_value.as_dictionary();
 assert(async_document[Variant("options")].as_dictionary()[Variant("quality")].as_string()=="high");
 auto unsupported=p.run_async(scheduler,dir/"unknown.asset",dir/"unused.bin").get();
 assert(!unsupported.success&&unsupported.error.find("Aucun importeur")!=std::string::npos);
 scheduler.shutdown();
 std::filesystem::remove_all(dir);
}
