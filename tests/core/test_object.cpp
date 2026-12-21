#include "core/object/object.h"

#include <cassert>

int main() {
	Object object;
	const ObjectID id = object.get_instance_id();
	assert(id != 0);
	assert(ObjectDB::get_instance(id) == &object);
	assert(ObjectDB::get_object_count() > 0);

	Object *dynamic_object = memnew(Object);
	const ObjectID dynamic_id = dynamic_object->get_instance_id();
	assert(ObjectDB::get_instance(dynamic_id) == dynamic_object);
	memdelete(dynamic_object);
	assert(ObjectDB::get_instance(dynamic_id) == nullptr);
	return 0;
}
