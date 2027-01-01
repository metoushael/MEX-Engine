#include "core/variant/variant.h"

#include <cassert>

int main() {
	Variant integer(42);
	assert(integer.get_type() == Variant::INT);
	assert(integer.as_int() == 42);

	Array shared;
	shared.push_back(Variant(1));
	Array alias = shared;
	alias[0] = Variant(2);
	assert(shared[0].as_int() == 2);

	Array copy = shared.duplicate();
	copy[0] = Variant(3);
	assert(shared[0].as_int() == 2);

	Dictionary dictionary;
	dictionary[Variant("key")] = Variant("value");
	Dictionary dictionary_alias = dictionary;
	dictionary_alias[Variant("key")] = Variant("updated");
	assert(dictionary[Variant("key")].as_string() == "updated");
	return 0;
}
