#include "javascript_util.h"

#include "sentry/common_defs.h"
#include "sentry/util/json_writer.h"

namespace sentry::javascript {

String attributes_to_json(const Dictionary &p_attributes) {
	if (p_attributes.is_empty()) {
		return String();
	}

	util::JSONWriter writer;
	writer.begin_object();

	Array keys = p_attributes.keys();
	for (int i = 0; i < keys.size(); i++) {
		const Variant &key = keys[i];
		String name = key.stringify();
		ERR_CONTINUE_MSG(name.is_empty(), "Sentry: Can't set attribute with an empty name.");
		Variant value = p_attributes[key];

		writer.key(name);
		switch (value.get_type()) {
			case Variant::BOOL: {
				writer.value_bool(value.operator bool());
			} break;
			case Variant::INT: {
				writer.value_int(value.operator int64_t());
			} break;
			case Variant::FLOAT: {
				writer.value_float(value.operator double());
			} break;
			case Variant::STRING:
			case Variant::STRING_NAME: {
				writer.value_string(value.operator String());
			} break;
			default: {
				// Stringify other types
				writer.value_string(value.stringify());
			} break;
		}
	}

	writer.end_object();
	return writer.get_string();
}

Variant sentry_js_object_get_attribute(const JSObjectPtr &p_object, const String &p_name) {
	ERR_FAIL_COND_V(!p_object, Variant());

	JSObjectPtr attributes_obj = p_object->get("attributes").as_object();
	if (!attributes_obj) {
		return Variant();
	}

	JSValue attr_val = attributes_obj->get(p_name.utf8().get_data());

	// Attributes can be stored either as a typed object { value, type } or as a raw primitive.
	JSObjectPtr attr_obj = attr_val.as_object();
	if (attr_obj) {
		// Typed attribute - return the underlying value.
		return attr_obj->get("value").as_variant();
	}

	// Raw primitive value.
	switch (attr_val.get_type()) {
		case JSValueType::BOOL: {
			return attr_val.as_bool();
		} break;
		case JSValueType::INT: {
			return attr_val.as_int();
		} break;
		case JSValueType::DOUBLE: {
			return attr_val.as_double();
		} break;
		case JSValueType::STRING: {
			return attr_val.as_string();
		} break;
		default: {
			return Variant();
		}
	}
}

void sentry_js_object_set_attribute(const JSObjectPtr &p_object, const String &p_name, const Variant &p_value) {
	ERR_FAIL_COND(!p_object);

	JSObjectPtr attr_obj = p_object->get_or_create_object_property("attributes");
	ERR_FAIL_COND(!attr_obj);

	switch (p_value.get_type()) {
		case Variant::Type::BOOL: {
			attr_obj->set(p_name.utf8().get_data(), p_value.operator bool());
		} break;
		case Variant::Type::INT: {
			attr_obj->set(p_name.utf8().get_data(), p_value.operator int64_t());
		} break;
		case Variant::Type::FLOAT: {
			attr_obj->set(p_name.utf8().get_data(), p_value.operator double());
		} break;
		case Variant::Type::STRING: {
			attr_obj->set(p_name.utf8().get_data(), p_value.operator String().utf8().get_data());
		} break;
		default: {
			attr_obj->set(p_name.utf8().get_data(), p_value.stringify().utf8().get_data());
		}
	}
}

Variant js_value_to_variant(const JSValue &p_value, int p_depth) {
	switch (p_value.get_type()) {
		case JSValueType::NIL: {
			return Variant();
		}
		case JSValueType::BOOL: {
			return p_value.as_bool();
		}
		case JSValueType::INT: {
			return p_value.as_int();
		}
		case JSValueType::DOUBLE: {
			return p_value.as_double();
		}
		case JSValueType::STRING: {
			return p_value.as_string();
		}
		case JSValueType::BYTES: {
			return p_value.as_bytes();
		}
		case JSValueType::OBJECT: {
			JSObjectPtr obj = p_value.as_object();
			if (!obj) {
				return Variant();
			}

			if (obj->is_array()) {
				if (p_depth > VARIANT_CONVERSION_MAX_DEPTH) {
					ERR_PRINT_ONCE("Sentry: Maximum Variant conversion depth reached!");
					return Array();
				}

				int64_t len = obj->get("length").as_int();
				Array arr;
				for (int64_t i = 0; i < len; i++) {
					arr.append(js_value_to_variant(obj->get(itos(i).ascii().get_data()), p_depth + 1));
				}
				return arr;
			}

			if (p_depth > VARIANT_CONVERSION_MAX_DEPTH) {
				ERR_PRINT_ONCE("Sentry: Maximum Variant conversion depth reached!");
				return Dictionary();
			}

			Dictionary dict;
			JSObjectPtr keys = obj->get_keys();
			if (keys) {
				int64_t len = keys->get("length").as_int();
				for (int64_t i = 0; i < len; i++) {
					String key = keys->get(itos(i).ascii().get_data()).as_string();
					dict[key] = js_value_to_variant(obj->get(key.utf8().get_data()), p_depth + 1);
				}
			}
			return dict;
		}
		default: {
			return Variant();
		}
	}
}

} // namespace sentry::javascript
