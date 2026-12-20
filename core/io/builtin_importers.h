#pragma once

#include "core/io/import_pipeline.h"

namespace mex::io {

// Importeurs natifs sans dépendance externe. Ils valident le contenu avant de copier
// la source dans le dossier d'import et exposent des métadonnées exploitables par l'éditeur.
class ObjModelImporter final : public ResourceImporter {
public:
    std::string name() const override { return "Wavefront OBJ"; }
    bool supports(const std::filesystem::path &source) const override;
    ImportResult import_resource(const std::filesystem::path &source,
            const std::filesystem::path &destination, const ImportOptions &options) override;
};

class TextureImporter final : public ResourceImporter {
public:
    std::string name() const override { return "Texture image"; }
    bool supports(const std::filesystem::path &source) const override;
    ImportResult import_resource(const std::filesystem::path &source,
            const std::filesystem::path &destination, const ImportOptions &options) override;
};

class WavAudioImporter final : public ResourceImporter {
public:
    std::string name() const override { return "WAVE audio"; }
    bool supports(const std::filesystem::path &source) const override;
    ImportResult import_resource(const std::filesystem::path &source,
            const std::filesystem::path &destination, const ImportOptions &options) override;
};

bool register_builtin_importers(ImportRegistry &registry);

} // namespace mex::io
