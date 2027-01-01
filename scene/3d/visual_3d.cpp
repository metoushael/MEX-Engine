#include <algorithm>
#include <cmath>
#include <map>
#include "visual_3d.h"

#include "scene/3d/skeleton_3d.h"
#include "scene/main/scene_tree.h"
#include "scene/resources/shape_3d.h"

#define RS3D RenderingServer3D::get_singleton()

typedef RenderingServer3D::Line Line;

// ---------------------------------------------------------------------------
// MeshInstance3D
// ---------------------------------------------------------------------------
int MeshInstance3D::_calculate_lod_index() const {
	if (lod_meshes.empty() || !is_inside_tree() || !get_tree()) return -1;
	Camera3D *camera = Object::cast_to<Camera3D>(ObjectDB::get_instance(get_tree()->get_current_camera_3d()));
	if (!camera) return -1;
	const real_t distance = (camera->get_global_position() - get_global_position()).length();
	int selected = -1;
	for (size_t i = 0; i < lod_meshes.size(); ++i) {
		if (distance >= lod_meshes[i].first) selected = (int)i;
		else break;
	}
	return selected;
}

Ref<Mesh> MeshInstance3D::_get_selected_mesh() const {
	return current_lod_index >= 0 && current_lod_index < (int)lod_meshes.size() ? lod_meshes[current_lod_index].second : mesh;
}

void MeshInstance3D::_update_instance() {
	current_lod_index = _calculate_lod_index();
	if (!instance.is_valid()) {
		return;
	}
	const Ref<Mesh> selected_mesh = _get_selected_mesh();
	RS3D->instance_set_mesh(instance, selected_mesh.is_valid() ? selected_mesh->get_rid() : RID());
	if (current_lod_index < 0) _update_skin(true);
	else set_process_internal(true);
	// Matériau : celui du nœud, sinon celui que le fichier du maillage a fourni (texture d'un .glb).
	RID material_rid;
	if (material_override.is_valid()) {
		material_rid = material_override->get_rid();
	} else if (ArrayMesh *own = Object::cast_to<ArrayMesh>(selected_mesh.ptr())) {
		if (Material *mesh_material = Object::cast_to<Material>(own->get_material().ptr())) {
			material_rid = mesh_material->get_rid();
		}
	}
	RS3D->instance_set_material(instance, material_rid);
	RS3D->instance_set_cast_shadows(instance, cast_shadow);
	RS3D->instance_set_transform(instance, get_global_transform());
	RS3D->instance_set_visible(instance, is_visible_in_tree());
}

// Maillage avec peau placé sous un Skeleton3D : on recalcule les sommets quand la pose change
// (calcul sur le processeur ; Godot le fait sur la carte graphique).
Array MeshInstance3D::get_skin_weights() const {
    Array out;
    for (const Variant &v:skin_weights.vec()) out.push_back(Variant(v.as_array().duplicate()));
    return out;
}
void MeshInstance3D::set_skin_weights(const Array &weights) {
    skin_weights=Array();
    for (const Variant &v:weights.vec()) skin_weights.push_back(Variant(v.as_array().duplicate()));
    skin_weights_dirty=true; skin_version=0;
}
float MeshInstance3D::get_skin_weight(int vertex,int bone) const {
    if (vertex>=0 && vertex<skin_weights.size()) {
        const Array row=skin_weights[vertex].as_array();
        for (const Variant &v:row.vec()) {
            Vector2 pair=v.as_vector2(); if ((int)pair.x==bone) return pair.y;
        }
        return 0;
    }
    const auto *m=Object::cast_to<ArrayMesh>(mesh.ptr());
    if (!m || vertex<0 || vertex>=(int)m->get_skin().size()) return 0;
    const auto &v=m->get_skin()[vertex];
    for(int k=0;k<4;++k) if(v.bones[k]==bone) return v.weights[k];
    return 0;
}
void MeshInstance3D::_build_skin_override(Skeleton3D *s) {
    override_skin.clear(); skin_weights_dirty=false;
    const auto *m=Object::cast_to<ArrayMesh>(mesh.ptr());
    if (!m || !s || skin_weights.size()!=(int)m->get_vertices().size()) return;
    std::vector<Transform3D> rest(s->get_bone_count());
    for (int i=0;i<s->get_bone_count();++i) {
        std::vector<int> chain;
        for(int at=i;at>=0 && chain.size()<rest.size();at=s->get_bone_parent(at)) chain.push_back(at);
        Transform3D t;
        for (auto it=chain.rbegin();it!=chain.rend();++it) {
            int b=*it;
            t=t*Transform3D(s->get_bone_rest_quaternion(b).to_basis().scaled_local(s->get_bone_rest_scale(b)),s->get_bone_rest_position(b));
        }
        rest[i]=t.affine_inverse();
    }
    override_skin.resize(skin_weights.size());
    for (int i=0;i<skin_weights.size();++i) {
        Array row=skin_weights[i].as_array(); auto &v=override_skin[i];
        float total=0;
        for (int k=0;k<row.size() && k<4;++k) {
            Vector2 pair=row[k].as_vector2(); int b=(int)pair.x;
            if (b<0 || b>=s->get_bone_count() || !std::isfinite(pair.y) || pair.y<=0) continue;
            v.bones[k]=b; v.weights[k]=pair.y; total+=pair.y;
            v.positions[k]=rest[b].xform(m->get_vertices()[i].position);
            v.normals[k]=rest[b].basis.xform(m->get_vertices()[i].normal).normalized();
        }
        if(total>0) for(float &w:v.weights) w/=total;
    }
}
bool MeshInstance3D::paint_skin_weight(int bone,const Vector3 &point,real_t radius,real_t strength,bool erase,int mirror) {
    auto *s=Object::cast_to<Skeleton3D>(get_parent());
    const auto *m=Object::cast_to<ArrayMesh>(mesh.ptr());
    if(!s || !m || bone<0 || bone>=s->get_bone_count() || radius<=0 || !std::isfinite(radius) || !std::isfinite(strength)) return false;
    const auto &vertices=m->get_vertices();
    Array next=get_skin_weights();
    if(next.size()!=(int)vertices.size()) {
        next=Array();
        for(size_t i=0;i<vertices.size();++i) {
            Array row;
            if(m->has_skin()) for(int k=0;k<4;++k) if(m->get_skin()[i].bones[k]>=0 && m->get_skin()[i].weights[k]>0)
                row.push_back(Variant(Vector2((float)m->get_skin()[i].bones[k],m->get_skin()[i].weights[k])));
            next.push_back(Variant(row));
        }
    }
    bool changed=false;
    auto paint=[&](int i,int b,float amount) {
        std::map<int,float> weights;
        for(const Variant &v:next[i].as_array().vec()) {
            Vector2 p=v.as_vector2(); weights[(int)p.x]+=p.y;
        }
        weights[b]=std::clamp(weights[b]+(erase?-amount:amount),0.0f,1.0f);
        std::vector<std::pair<int,float>> sorted(weights.begin(),weights.end());
        std::sort(sorted.begin(),sorted.end(),[](auto a,auto b){return a.second>b.second;});
        if(sorted.size()>4) sorted.resize(4);
        float total=0; for(auto p:sorted) total+=p.second;
        Array row;
        if(total>1e-6f) for(auto p:sorted) if(p.second>0) row.push_back(Variant(Vector2((float)p.first,p.second/total)));
        next[i]=Variant(row); changed=true;
    };
    for(int i=0;i<(int)vertices.size();++i) {
        float d=(vertices[i].position-point).length();
        if(d>=radius) continue;
        float amount=std::clamp((float)strength,0.0f,1.0f)*(1-d/radius);
        paint(i,bone,amount);
        if(mirror>=0 && mirror<s->get_bone_count()) {
            Vector3 target=vertices[i].position; target.x=-target.x;
            int best=-1; float dist=radius*.25f;
            for(int j=0;j<(int)vertices.size();++j) {
                float x=(vertices[j].position-target).length();
                if(x<dist) {dist=x;best=j;}
            }
            if(best>=0 && (best!=i || mirror!=bone)) paint(best,mirror,amount);
        }
    }
    if(changed) set_skin_weights(next);
    return changed;
}

void MeshInstance3D::_update_skin(bool p_force) {
	ArrayMesh *array_mesh = Object::cast_to<ArrayMesh>(mesh.ptr());
	Skeleton3D *skeleton = is_inside_tree() ? Object::cast_to<Skeleton3D>(get_parent()) : nullptr;
	const bool skinned = RS3D && instance.is_valid() && array_mesh && (array_mesh->has_skin() || skin_weights.size()) && skeleton && skeleton->get_bone_count() > 0;
	set_process_internal(skinned || !lod_meshes.empty());
	if (!skinned) {
		skin_skeleton = 0;
		return;
	}
	if (!p_force && !is_visible_in_tree()) {
		return; // caché : rien à déformer, le calcul reprendra à la prochaine image visible
	}
	if (!p_force && skin_skeleton == skeleton->get_instance_id() && skin_version == skeleton->get_pose_version()) {
		return;
	}
	skin_skeleton = skeleton->get_instance_id();
	skin_version = skeleton->get_pose_version();
	if (!skinned_mesh.is_valid()) {
		skinned_mesh = RS3D->mesh_create();
	}
	std::vector<RenderingServer3D::Vertex> deformed = array_mesh->get_vertices();
    if (skin_weights_dirty) _build_skin_override(skeleton);
    ArrayMesh::apply_skin(override_skin.empty()?array_mesh->get_skin():override_skin, skeleton->get_bone_global_poses(), deformed);
	RS3D->mesh_set_data(skinned_mesh, deformed, array_mesh->get_indices());
	RS3D->instance_set_mesh(instance, skinned_mesh);
}

void MeshInstance3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_INTERNAL_PROCESS: {
			const int lod = _calculate_lod_index();
			if (lod != current_lod_index) _update_instance();
			if (current_lod_index < 0) _update_skin(false);
		} break;
		case NOTIFICATION_ENTER_TREE: {
			if (RS3D && !instance.is_valid()) {
				instance = RS3D->instance_create(get_tree()->get_scenario());
			}
			if (!lod_meshes.empty()) set_process_internal(true);
			_update_instance();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			if (RS3D && instance.is_valid()) {
				RS3D->free_rid(instance);
			}
			instance = RID();
		} break;
		case NOTIFICATION_TRANSFORM_CHANGED: {
			if (instance.is_valid()) {
				RS3D->instance_set_transform(instance, get_global_transform());
			}
		} break;
		case NOTIFICATION_VISIBILITY_CHANGED_3D: {
			if (instance.is_valid()) {
				RS3D->instance_set_visible(instance, is_visible_in_tree());
			}
		} break;
	}
}

void MeshInstance3D::set_mesh(const Ref<Mesh> &p_mesh) {
    if (mesh.ptr()!=p_mesh.ptr()) { skin_weights=Array(); override_skin.clear(); skin_weights_dirty=true; skin_version=0; }
	mesh = p_mesh;
	_update_instance();
}

void MeshInstance3D::set_lod_mesh(real_t p_min_distance, const Ref<Mesh> &p_mesh) {
	if (!std::isfinite(p_min_distance) || p_min_distance < 0 || p_mesh.is_null()) return;
	for (auto &level : lod_meshes) {
		if (std::fabs(level.first - p_min_distance) < 0.001f) { level.second = p_mesh; current_lod_index = -2; _update_instance(); return; }
	}
	lod_meshes.emplace_back(p_min_distance, p_mesh);
	std::sort(lod_meshes.begin(), lod_meshes.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	current_lod_index = -2;
	if (is_inside_tree()) set_process_internal(true);
	_update_instance();
}

void MeshInstance3D::set_lod_levels(const Array &p_levels) {
	std::vector<std::pair<real_t, Ref<Mesh>>> parsed;
	parsed.reserve((size_t)p_levels.size());
	for (const Variant &value : p_levels.vec()) {
		if (value.get_type() != Variant::DICTIONARY) return;
		const Dictionary level = value.as_dictionary();
		const real_t distance = (real_t)level.get(Variant("distance"), Variant(-1.0)).as_float();
		Ref<Mesh> level_mesh(Object::cast_to<Mesh>(level.get(Variant("mesh"), Variant()).as_object()));
		if (!std::isfinite(distance) || distance < 0 || level_mesh.is_null()) return;
		parsed.emplace_back(distance, level_mesh);
	}
	std::sort(parsed.begin(), parsed.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
	for (size_t i = 1; i < parsed.size(); ++i) if (std::fabs(parsed[i].first - parsed[i - 1].first) < 0.001f) return;
	lod_meshes = std::move(parsed);
	current_lod_index = -2;
	if (is_inside_tree()) set_process_internal(!lod_meshes.empty());
	_update_instance();
}

Array MeshInstance3D::get_lod_levels() const {
	Array levels;
	for (const auto &level : lod_meshes) {
		Dictionary value;
		value[Variant("distance")] = Variant(level.first);
		value[Variant("mesh")] = Variant(level.second);
		levels.push_back(Variant(value));
	}
	return levels;
}

void MeshInstance3D::clear_lod_meshes() {
	lod_meshes.clear();
	current_lod_index = -2;
	_update_instance();
	if (is_inside_tree()) _update_skin(false);
}

void MeshInstance3D::set_material_override(const Ref<Material> &p_material) {
	material_override = p_material;
	_update_instance();
}

void MeshInstance3D::set_cast_shadow(bool p_enabled) {
	cast_shadow = p_enabled;
	_update_instance();
}

bool MeshInstance3D::_edit_get_aabb(AABB &r_aabb) const {
	if (mesh.is_null()) {
		return false;
	}
	r_aabb = mesh->get_aabb();
	return true;
}

MeshInstance3D::~MeshInstance3D() {
	if (RS3D && instance.is_valid()) {
		RS3D->free_rid(instance);
	}
	if (RS3D && skinned_mesh.is_valid()) {
		RS3D->free_rid(skinned_mesh);
	}
}

void MeshInstance3D::_bind_methods() {
    ClassDB::bind_method(D_METHOD("set_skin_weights","weights"), &MeshInstance3D::set_skin_weights);
    ClassDB::bind_method(D_METHOD("get_skin_weights"), &MeshInstance3D::get_skin_weights);

	ClassDB::bind_method(D_METHOD("set_mesh", "mesh"), &MeshInstance3D::set_mesh);
	ClassDB::bind_method(D_METHOD("get_mesh"), &MeshInstance3D::get_mesh);
	ClassDB::bind_method(D_METHOD("set_lod_mesh", "minimum_distance", "mesh"), &MeshInstance3D::set_lod_mesh);
	ClassDB::bind_method(D_METHOD("set_lod_levels", "levels"), &MeshInstance3D::set_lod_levels);
	ClassDB::bind_method(D_METHOD("get_lod_levels"), &MeshInstance3D::get_lod_levels);
	ClassDB::bind_method(D_METHOD("clear_lod_meshes"), &MeshInstance3D::clear_lod_meshes);
	ClassDB::bind_method(D_METHOD("get_lod_count"), &MeshInstance3D::get_lod_count);
	ClassDB::bind_method(D_METHOD("get_current_lod_index"), &MeshInstance3D::get_current_lod_index);
	ClassDB::bind_method(D_METHOD("set_material_override", "material"), &MeshInstance3D::set_material_override);
	ClassDB::bind_method(D_METHOD("get_material_override"), &MeshInstance3D::get_material_override);
	ClassDB::bind_method(D_METHOD("set_cast_shadow", "enabled"), &MeshInstance3D::set_cast_shadow);
	ClassDB::bind_method(D_METHOD("get_cast_shadow"), &MeshInstance3D::get_cast_shadow);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "mesh", PROPERTY_HINT_RESOURCE_TYPE, "Mesh"), "set_mesh", "get_mesh");
    ADD_PROPERTY(PropertyInfo(Variant::ARRAY,"skin_weights",PROPERTY_HINT_NONE,"",PROPERTY_USAGE_NO_EDITOR),"set_skin_weights","get_skin_weights");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "lod_levels"), "set_lod_levels", "get_lod_levels");
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "material_override", PROPERTY_HINT_RESOURCE_TYPE, "Material"), "set_material_override", "get_material_override");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "cast_shadow"), "set_cast_shadow", "get_cast_shadow");
}

// ---------------------------------------------------------------------------
// Camera3D
// ---------------------------------------------------------------------------
void Camera3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			// La première caméra de la scène devient la caméra active.
			if (current || !ObjectDB::get_instance(get_tree()->get_current_camera_3d())) {
				make_current();
			}
		} break;
		case NOTIFICATION_EXIT_TREE: {
			if (is_current()) {
				get_tree()->set_current_camera_3d(0);
			}
		} break;
	}
}

void Camera3D::set_current(bool p_current) {
	current = p_current;
	if (!is_inside_tree()) {
		return;
	}
	if (p_current) {
		make_current();
	} else {
		clear_current();
	}
}

void Camera3D::make_current() {
	current = true;
	if (is_inside_tree()) {
		get_tree()->set_current_camera_3d(get_instance_id());
	}
}

void Camera3D::clear_current() {
	current = false;
	if (is_current()) {
		get_tree()->set_current_camera_3d(0);
	}
}

bool Camera3D::is_current() const {
	return is_inside_tree() && get_tree()->get_current_camera_3d() == get_instance_id();
}

real_t Camera3D::_get_aspect() const {
	if (!is_inside_tree()) {
		return 16.0f / 9.0f;
	}
	const Size2 s = get_tree()->get_viewport_size();
	return s.y > 0 ? s.x / s.y : 1.0f;
}

RenderingServer3D::CameraData Camera3D::get_camera_data() const {
	RenderingServer3D::CameraData cd;
	// La caméra ignore l'échelle : seules la position et l'orientation comptent.
	cd.transform = get_global_transform().orthonormalized();
	cd.orthogonal = projection == PROJECTION_ORTHOGONAL;
	cd.fov = fov;
	cd.size = size;
	cd.z_near = z_near;
	cd.z_far = std::max(z_far, z_near + 0.01f);
	return cd;
}

Vector2 Camera3D::unproject_position(const Vector3 &p_world) const {
	const RenderingServer3D::CameraData cd = get_camera_data();
	const Size2 s = is_inside_tree() ? get_tree()->get_viewport_size() : Size2(1, 1);
	const Vector3 view = cd.transform.affine_inverse().xform(p_world);
	const Vector3 ndc = cd.get_projection(_get_aspect()).xform(view);
	return Vector2((ndc.x * 0.5f + 0.5f) * s.x, (0.5f - ndc.y * 0.5f) * s.y);
}

bool Camera3D::is_position_behind(const Vector3 &p_world) const {
	const Transform3D t = get_global_transform().orthonormalized();
	return (p_world - t.origin).dot(-t.basis.get_column(2)) < z_near;
}

// Coordonnées normalisées (-1..1, Y vers le haut) d'un point de l'écran.
static Vector2 _screen_to_ndc(const Vector2 &p_screen, const Size2 &p_size) {
	return Vector2(p_screen.x / std::max(p_size.x, 1.0f) * 2.0f - 1.0f, 1.0f - p_screen.y / std::max(p_size.y, 1.0f) * 2.0f);
}

Vector3 Camera3D::project_ray_origin(const Vector2 &p_screen) const {
	const Transform3D t = get_global_transform().orthonormalized();
	if (projection == PROJECTION_PERSPECTIVE) {
		return t.origin;
	}
	const Size2 s = is_inside_tree() ? get_tree()->get_viewport_size() : Size2(1, 1);
	const Vector2 ndc = _screen_to_ndc(p_screen, s);
	return t.xform(Vector3(ndc.x * size * 0.5f * _get_aspect(), ndc.y * size * 0.5f, -z_near));
}

Vector3 Camera3D::project_ray_normal(const Vector2 &p_screen) const {
	const Transform3D t = get_global_transform().orthonormalized();
	if (projection == PROJECTION_ORTHOGONAL) {
		return -t.basis.get_column(2);
	}
	const Size2 s = is_inside_tree() ? get_tree()->get_viewport_size() : Size2(1, 1);
	const Vector2 ndc = _screen_to_ndc(p_screen, s);
	const real_t half = std::tan(Math::deg_to_rad(fov) * 0.5f);
	return t.basis.xform(Vector3(ndc.x * half * _get_aspect(), ndc.y * half, -1)).normalized();
}

Vector3 Camera3D::project_position(const Vector2 &p_screen, real_t p_depth) const {
	const Vector3 origin = project_ray_origin(p_screen);
	const Vector3 dir = project_ray_normal(p_screen);
	// p_depth est mesurée le long de l'axe de visée, pas le long du rayon.
	const Vector3 forward = -get_global_transform().orthonormalized().basis.get_column(2);
	const real_t along = dir.dot(forward);
	return origin + dir * (along > 1e-6f ? p_depth / along : p_depth);
}

void Camera3D::_edit_get_gizmo_lines(std::vector<Line> *r_lines) const {
	const Transform3D t = get_global_transform().orthonormalized();
	const Color color(0.85f, 0.45f, 0.9f, 1);
	const real_t aspect = _get_aspect();
	Vector3 corners_near[4], corners_far[4];
	const real_t depth = 1.0f;
	for (int i = 0; i < 4; i++) {
		const real_t sx = (i == 0 || i == 3) ? -1.0f : 1.0f;
		const real_t sy = i < 2 ? -1.0f : 1.0f;
		if (projection == PROJECTION_PERSPECTIVE) {
			const real_t half = std::tan(Math::deg_to_rad(fov) * 0.5f) * depth;
			corners_near[i] = t.origin;
			corners_far[i] = t.xform(Vector3(sx * half * aspect, sy * half, -depth));
		} else {
			const real_t half = size * 0.5f;
			corners_near[i] = t.xform(Vector3(sx * half * aspect, sy * half, 0));
			corners_far[i] = t.xform(Vector3(sx * half * aspect, sy * half, -depth));
		}
	}
	for (int i = 0; i < 4; i++) {
		r_lines->push_back({ corners_near[i], corners_far[i], color });
		r_lines->push_back({ corners_far[i], corners_far[(i + 1) % 4], color });
		if (projection == PROJECTION_ORTHOGONAL) {
			r_lines->push_back({ corners_near[i], corners_near[(i + 1) % 4], color });
		}
	}
	// Petit triangle indiquant le haut de l'image.
	const Vector3 top = (corners_far[2] + corners_far[3]) * 0.5f;
	const Vector3 up = t.basis.get_column(1) * (corners_far[2] - corners_far[1]).length() * 0.3f;
	const Vector3 side = (corners_far[2] - corners_far[3]) * 0.15f;
	r_lines->push_back({ top - side, top + up, color });
	r_lines->push_back({ top + side, top + up, color });
}

void Camera3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_projection", "projection"), &Camera3D::set_projection);
	ClassDB::bind_method(D_METHOD("get_projection"), &Camera3D::get_projection);
	ClassDB::bind_method(D_METHOD("set_fov", "fov"), &Camera3D::set_fov);
	ClassDB::bind_method(D_METHOD("get_fov"), &Camera3D::get_fov);
	ClassDB::bind_method(D_METHOD("set_size", "size"), &Camera3D::set_size);
	ClassDB::bind_method(D_METHOD("get_size"), &Camera3D::get_size);
	ClassDB::bind_method(D_METHOD("set_near", "near"), &Camera3D::set_near);
	ClassDB::bind_method(D_METHOD("get_near"), &Camera3D::get_near);
	ClassDB::bind_method(D_METHOD("set_far", "far"), &Camera3D::set_far);
	ClassDB::bind_method(D_METHOD("get_far"), &Camera3D::get_far);
	ClassDB::bind_method(D_METHOD("set_current", "current"), &Camera3D::set_current);
	ClassDB::bind_method(D_METHOD("get_current_flag"), &Camera3D::get_current_flag);
	ClassDB::bind_method(D_METHOD("make_current"), &Camera3D::make_current);
	ClassDB::bind_method(D_METHOD("clear_current"), &Camera3D::clear_current);
	ClassDB::bind_method(D_METHOD("is_current"), &Camera3D::is_current);
	ClassDB::bind_method(D_METHOD("unproject_position", "world_position"), &Camera3D::unproject_position);
	ClassDB::bind_method(D_METHOD("is_position_behind", "world_position"), &Camera3D::is_position_behind);
	ClassDB::bind_method(D_METHOD("project_ray_origin", "screen_position"), &Camera3D::project_ray_origin);
	ClassDB::bind_method(D_METHOD("project_ray_normal", "screen_position"), &Camera3D::project_ray_normal);
	ClassDB::bind_method(D_METHOD("project_position", "screen_position", "depth"), &Camera3D::project_position);

	ADD_PROPERTY(PropertyInfo(Variant::INT, "projection", PROPERTY_HINT_ENUM, "Perspective,Orthogonal"), "set_projection", "get_projection");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "fov", PROPERTY_HINT_RANGE, "1,179,0.1"), "set_fov", "get_fov");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "size", PROPERTY_HINT_RANGE, "0.01,1000,0.01"), "set_size", "get_size");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "near", PROPERTY_HINT_RANGE, "0.001,10,0.001"), "set_near", "get_near");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "far", PROPERTY_HINT_RANGE, "0.1,10000,0.1"), "set_far", "get_far");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "current"), "set_current", "get_current_flag");
}

// ---------------------------------------------------------------------------
// Light3D
// ---------------------------------------------------------------------------
void Light3D::_update_light() {
	if (!light.is_valid()) {
		return;
	}
	RS3D->light_set_data(light, data);
	RS3D->light_set_transform(light, get_global_transform().orthonormalized());
	RS3D->light_set_visible(light, is_visible_in_tree());
}

void Light3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			if (RS3D && !light.is_valid()) {
				light = RS3D->light_create(get_tree()->get_scenario());
			}
			_update_light();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			if (RS3D && light.is_valid()) {
				RS3D->free_rid(light);
			}
			light = RID();
		} break;
		case NOTIFICATION_TRANSFORM_CHANGED:
		case NOTIFICATION_VISIBILITY_CHANGED_3D: {
			_update_light();
		} break;
	}
}

void Light3D::set_color(const Color &p_color) {
	data.color = p_color;
	_update_light();
}

void Light3D::set_energy(real_t p_energy) {
	data.energy = std::max(p_energy, (real_t)0);
	_update_light();
}

Light3D::~Light3D() {
	if (RS3D && light.is_valid()) {
		RS3D->free_rid(light);
	}
}

void Light3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_color", "color"), &Light3D::set_color);
	ClassDB::bind_method(D_METHOD("get_color"), &Light3D::get_color);
	ClassDB::bind_method(D_METHOD("set_energy", "energy"), &Light3D::set_energy);
	ClassDB::bind_method(D_METHOD("get_energy"), &Light3D::get_energy);
	ADD_PROPERTY(PropertyInfo(Variant::COLOR, "color"), "set_color", "get_color");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "energy", PROPERTY_HINT_RANGE, "0,16,0.01"), "set_energy", "get_energy");
}

static const Color LIGHT_GIZMO_COLOR(1.0f, 0.85f, 0.3f, 1);

// --- DirectionalLight3D ---
void DirectionalLight3D::set_shadow(bool p_enabled) {
	data.shadow = p_enabled;
	_update_light();
}

void DirectionalLight3D::_edit_get_gizmo_lines(std::vector<Line> *r_lines) const {
	const Transform3D t = get_global_transform().orthonormalized();
	const Vector3 x(1, 0, 0), y(0, 1, 0);
	DebugLines3D::add_arc(r_lines, t, Vector3(), x, y, 0.3f, 0, (real_t)Math_TAU, LIGHT_GIZMO_COLOR, 16);
	for (int i = 0; i < 4; i++) {
		const real_t a = (real_t)i * (real_t)Math_PI * 0.5f;
		const Vector3 p(std::cos(a) * 0.3f, std::sin(a) * 0.3f, 0);
		r_lines->push_back({ t.xform(p), t.xform(p + Vector3(0, 0, -1.0f)), LIGHT_GIZMO_COLOR });
	}
	r_lines->push_back({ t.origin, t.xform(Vector3(0, 0, -1.5f)), LIGHT_GIZMO_COLOR });
}

void DirectionalLight3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_shadow", "enabled"), &DirectionalLight3D::set_shadow);
	ClassDB::bind_method(D_METHOD("has_shadow"), &DirectionalLight3D::has_shadow);
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "shadow_enabled"), "set_shadow", "has_shadow");
}

// --- OmniLight3D ---
void OmniLight3D::set_range(real_t p_range) {
	data.range = std::max(p_range, (real_t)0.01);
	_update_light();
}

void OmniLight3D::set_attenuation(real_t p_attenuation) {
	data.attenuation = std::max(p_attenuation, (real_t)0.01);
	_update_light();
}

void OmniLight3D::_edit_get_gizmo_lines(std::vector<Line> *r_lines) const {
	Transform3D t;
	t.origin = get_global_transform().origin;
	const Vector3 x(1, 0, 0), y(0, 1, 0), z(0, 0, 1);
	const real_t tau = (real_t)Math_TAU;
	DebugLines3D::add_arc(r_lines, t, Vector3(), x, y, data.range, 0, tau, LIGHT_GIZMO_COLOR);
	DebugLines3D::add_arc(r_lines, t, Vector3(), x, z, data.range, 0, tau, LIGHT_GIZMO_COLOR);
	DebugLines3D::add_arc(r_lines, t, Vector3(), y, z, data.range, 0, tau, LIGHT_GIZMO_COLOR);
}

void OmniLight3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_range", "range"), &OmniLight3D::set_range);
	ClassDB::bind_method(D_METHOD("get_range"), &OmniLight3D::get_range);
	ClassDB::bind_method(D_METHOD("set_attenuation", "attenuation"), &OmniLight3D::set_attenuation);
	ClassDB::bind_method(D_METHOD("get_attenuation"), &OmniLight3D::get_attenuation);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "range", PROPERTY_HINT_RANGE, "0.01,500,0.01"), "set_range", "get_range");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "attenuation", PROPERTY_HINT_RANGE, "0.01,8,0.01"), "set_attenuation", "get_attenuation");
}

// --- SpotLight3D ---
void SpotLight3D::set_range(real_t p_range) {
	data.range = std::max(p_range, (real_t)0.01);
	_update_light();
}

void SpotLight3D::set_attenuation(real_t p_attenuation) {
	data.attenuation = std::max(p_attenuation, (real_t)0.01);
	_update_light();
}

void SpotLight3D::set_spot_angle(real_t p_degrees) {
	data.spot_angle = Math::clamp(p_degrees, (real_t)1, (real_t)89);
	_update_light();
}

void SpotLight3D::_edit_get_gizmo_lines(std::vector<Line> *r_lines) const {
	const Transform3D t = get_global_transform().orthonormalized();
	const real_t angle = Math::deg_to_rad(data.spot_angle);
	const real_t depth = std::cos(angle) * data.range;
	const real_t radius = std::sin(angle) * data.range;
	DebugLines3D::add_arc(r_lines, t, Vector3(0, 0, -depth), Vector3(1, 0, 0), Vector3(0, 1, 0), radius, 0, (real_t)Math_TAU, LIGHT_GIZMO_COLOR);
	for (int i = 0; i < 4; i++) {
		const real_t a = (real_t)i * (real_t)Math_PI * 0.5f;
		r_lines->push_back({ t.origin, t.xform(Vector3(std::cos(a) * radius, std::sin(a) * radius, -depth)), LIGHT_GIZMO_COLOR });
	}
}

void SpotLight3D::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_range", "range"), &SpotLight3D::set_range);
	ClassDB::bind_method(D_METHOD("get_range"), &SpotLight3D::get_range);
	ClassDB::bind_method(D_METHOD("set_attenuation", "attenuation"), &SpotLight3D::set_attenuation);
	ClassDB::bind_method(D_METHOD("get_attenuation"), &SpotLight3D::get_attenuation);
	ClassDB::bind_method(D_METHOD("set_spot_angle", "degrees"), &SpotLight3D::set_spot_angle);
	ClassDB::bind_method(D_METHOD("get_spot_angle"), &SpotLight3D::get_spot_angle);
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "range", PROPERTY_HINT_RANGE, "0.01,500,0.01"), "set_range", "get_range");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "attenuation", PROPERTY_HINT_RANGE, "0.01,8,0.01"), "set_attenuation", "get_attenuation");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "spot_angle", PROPERTY_HINT_RANGE, "1,89,0.1"), "set_spot_angle", "get_spot_angle");
}

// ---------------------------------------------------------------------------
// WorldEnvironment
// ---------------------------------------------------------------------------
void WorldEnvironment::_update() {
	if (!is_inside_tree() || !RS3D) {
		return;
	}
	if (environment.is_valid()) {
		RS3D->scenario_set_environment(get_tree()->get_scenario(), environment->get_data());
	} else {
		RS3D->scenario_clear_environment(get_tree()->get_scenario());
	}
}

void WorldEnvironment::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_TREE: {
			_update();
		} break;
		case NOTIFICATION_EXIT_TREE: {
			if (RS3D) {
				RS3D->scenario_clear_environment(get_tree()->get_scenario());
			}
		} break;
	}
}

void WorldEnvironment::set_environment(const Ref<Environment> &p_environment) {
	if (environment.is_valid()) {
		environment->disconnect("changed", Callable(this, "_environment_changed"));
	}
	environment = p_environment;
	if (environment.is_valid()) {
		environment->connect("changed", Callable(this, "_environment_changed"));
	}
	_update();
}

void WorldEnvironment::_bind_methods() {
	ClassDB::bind_method(D_METHOD("set_environment", "environment"), &WorldEnvironment::set_environment);
	ClassDB::bind_method(D_METHOD("get_environment"), &WorldEnvironment::get_environment);
	ClassDB::bind_method(D_METHOD("_environment_changed"), &WorldEnvironment::_environment_changed);
	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "environment", PROPERTY_HINT_RESOURCE_TYPE, "Environment"), "set_environment", "get_environment");
}
