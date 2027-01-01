#include "core/io/resource.h"

#include <cassert>

int main() {
	Ref<Resource> resource(memnew(Resource));
	assert(resource.is_valid());
	resource->set_path("res://tests/cache-resource.mex");

	Ref<Resource> cached = ResourceCache::get("res://tests/cache-resource.mex");
	assert(cached.is_valid());
	assert(cached.ptr() == resource.ptr());

	resource->set_path("res://tests/cache-resource-renamed.mex");
	assert(ResourceCache::get("res://tests/cache-resource.mex").is_null());
	assert(ResourceCache::get("res://tests/cache-resource-renamed.mex").ptr() == resource.ptr());

	resource->set_path("");
	assert(ResourceCache::get("res://tests/cache-resource-renamed.mex").is_null());
	return 0;
}
