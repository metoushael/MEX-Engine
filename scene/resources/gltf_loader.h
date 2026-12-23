// Import des modèles glTF 2.0 (.glb et .gltf) sous forme de maillage (ArrayMesh).
//
// Écrit pour MEX d'après la spécification glTF 2.0 de Khronos ; Godot fait ce travail dans
// modules/gltf (GLTFDocument), bien plus complet. Ici : géométrie en triangles de toutes les
// mailles de la scène, transformations des nœuds appliquées, normales, coordonnées UV, couleurs
// de sommet multipliées par la couleur de base du matériau, peaux (os et poids par sommet) et
// animations des nœuds (position, rotation, échelle), texture de couleur de base (une seule par
// fichier : celle du premier matériau texturé) et émission des matériaux sans texture.
// Non repris : textures de relief / métal / rugosité, formes de mélange, caméras, lumières,
// accesseurs « sparse », extensions (Draco, etc.).
#pragma once

#include "core/io/resource_loader.h"
#include "core/math/quaternion.h"
#include "scene/resources/mesh.h"

#include <memory>

// Contenu d'un fichier glTF : le maillage dans sa pose de repos, sa peau, et de quoi construire
// un Skeleton3D (un os par nœud du fichier) avec ses animations.
struct GLTFData {
	struct Bone {
		String name;
		int parent = -1;
		Vector3 position;
		Quaternion rotation;
		Vector3 scale = Vector3(1, 1, 1);
	};
	struct Track {
		int bone = -1;
		int path = 0; // 0 position, 1 rotation, 2 échelle
		bool step = false; // sans interpolation
		std::vector<float> times;
		std::vector<float> values; // 3 nombres par clé (4 pour une rotation)
	};
	struct Clip {
		String name;
		float length = 0;
		std::vector<Track> tracks;
	};
	std::vector<RenderingServer3D::Vertex> vertices;
	std::vector<uint32_t> indices;
	std::vector<SkinVertex> skin;
	std::vector<Bone> bones;
	std::vector<Clip> clips;
	bool has_skins = false;
	// Image encodée (PNG, JPEG) de la texture de couleur de base ; vide s'il n'y en a pas.
	// Les sommets des matériaux SANS texture portent alors uv.x = GLTF_UV_PLAIN (voir le shader).
	std::vector<uint8_t> texture;
	// Paramètres PBR du matériau principal (optionnels, compatibles glTF 2.0).
	bool has_pbr_material = false;
	float metallic_factor = 1.0f;
	float roughness_factor = 1.0f;
	float normal_scale = 1.0f;
	float occlusion_strength = 1.0f;
	int alpha_mode = 0; // 0 = OPAQUE, 1 = MASK, 2 = BLEND
	float alpha_cutoff = 0.5f;
	bool double_sided = false;
	Color emissive_factor = Color(0, 0, 0, 1);
	std::vector<uint8_t> metallic_roughness_texture;
	std::vector<uint8_t> normal_texture;
	std::vector<uint8_t> occlusion_texture;
	std::vector<uint8_t> emissive_texture;
};

// Valeur de uv.x qui dit au shader « pas de texture pour ce sommet » ; uv.y porte alors la force
// d'émission du matériau (yeux qui brillent, flammes...).
const float GLTF_UV_PLAIN = -1000.0f;

Error gltf_load(const String &p_path, GLTFData &r_data, String *r_error = nullptr);
// Même lecture, gardée en mémoire : un fichier n'est analysé qu'une fois, même s'il sert à
// plusieurs maillages et squelettes (il est relu si le fichier change sur le disque).
std::shared_ptr<const GLTFData> gltf_load_shared(const String &p_path, String *r_error = nullptr);
// Vide les fichiers et les matériaux gardés en mémoire (à l'arrêt du moteur).
void gltf_clear_cache();

class ResourceFormatLoaderGLTF : public ResourceFormatLoader {
public:
	virtual void get_recognized_extensions(std::vector<String> *p_extensions) const override {
		p_extensions->push_back("glb");
		p_extensions->push_back("gltf");
	}
	virtual String get_resource_type(const String &p_path) const override { return "ArrayMesh"; }
	virtual Ref<Resource> load(const String &p_path, Error *r_error) override;
};
