#include "native_util.h"

#include "sentry/common_defs.h"

namespace sentry::native {

sentry_value_t variant_to_sentry_value(const Variant &p_variant, int p_depth) {
	switch (p_variant.get_type()) {
		case Variant::Type::NIL: {
			return sentry_value_new_null();
		} break;
		case Variant::Type::BOOL: {
			return sentry_value_new_bool((bool)p_variant);
		} break;
		case Variant::Type::INT: {
			return sentry_value_new_int64((int64_t)p_variant);
		} break;
		case Variant::Type::FLOAT: {
			return sentry_value_new_double((double)p_variant);
		} break;
		case Variant::Type::STRING: {
			return sentry_value_new_string(((String)p_variant).utf8().get_data());
		} break;
		case Variant::Type::DICTIONARY: {
			if (p_depth > VARIANT_CONVERSION_MAX_DEPTH) {
				ERR_PRINT_ONCE("Sentry: Maximum Variant conversion depth reached!");
				return sentry_value_new_string("{...}");
			}

			Dictionary dic = p_variant;
			sentry_value_t sentry_dic = sentry_value_new_object();
			const Array &keys = dic.keys();
			for (int i = 0; i < keys.size(); i++) {
				const Variant &key = keys[i];
				sentry_value_set_by_key(sentry_dic,
						key.stringify().utf8().get_data(),
						variant_to_sentry_value(dic[key], p_depth + 1));
			}
			return sentry_dic;
		} break;
		case Variant::Type::ARRAY:
		case Variant::Type::PACKED_BYTE_ARRAY:
		case Variant::Type::PACKED_INT32_ARRAY:
		case Variant::Type::PACKED_INT64_ARRAY:
		case Variant::Type::PACKED_FLOAT32_ARRAY:
		case Variant::Type::PACKED_FLOAT64_ARRAY:
		case Variant::Type::PACKED_STRING_ARRAY:
		case Variant::Type::PACKED_VECTOR2_ARRAY:
		case Variant::Type::PACKED_VECTOR3_ARRAY:
		case Variant::Type::PACKED_COLOR_ARRAY:
		case Variant::Type::PACKED_VECTOR4_ARRAY: {
			if (p_depth > VARIANT_CONVERSION_MAX_DEPTH) {
				ERR_PRINT_ONCE("Sentry: Maximum Variant conversion depth reached!");
				return sentry_value_new_string("[...]");
			}

			bool oob = false;
			bool valid = true;
			int i = 0;
			sentry_value_t sentry_list = sentry_value_new_list();
			do {
				Variant item = p_variant.get_indexed(i++, valid, oob);
				if (valid) {
					sentry_value_append(sentry_list, variant_to_sentry_value(item, p_depth + 1));
				}
			} while (!oob);
			return sentry_list;
		} break;
		default: {
			return sentry_value_new_string(p_variant.stringify().utf8().get_data());
		} break;
	}
}

Variant sentry_value_to_variant(sentry_value_t p_value, int p_depth) {
	switch (sentry_value_get_type(p_value)) {
		case SENTRY_VALUE_TYPE_NULL: {
			return Variant();
		}
		case SENTRY_VALUE_TYPE_BOOL: {
			return static_cast<bool>(sentry_value_is_true(p_value));
		}
		case SENTRY_VALUE_TYPE_INT32: {
			return static_cast<int64_t>(sentry_value_as_int32(p_value));
		}
		case SENTRY_VALUE_TYPE_INT64: {
			return sentry_value_as_int64(p_value);
		}
		case SENTRY_VALUE_TYPE_UINT64: {
			return static_cast<uint64_t>(sentry_value_as_uint64(p_value));
		}
		case SENTRY_VALUE_TYPE_DOUBLE: {
			return sentry_value_as_double(p_value);
		}
		case SENTRY_VALUE_TYPE_STRING: {
			return String::utf8(sentry_value_as_string(p_value));
		}
		case SENTRY_VALUE_TYPE_LIST: {
			if (p_depth > VARIANT_CONVERSION_MAX_DEPTH) {
				ERR_PRINT_ONCE("Sentry: Maximum Variant conversion depth reached!");
				return Array();
			}

			Array list;
			size_t len = sentry_value_get_length(p_value);
			for (size_t i = 0; i < len; i++) {
				list.append(sentry_value_to_variant(sentry_value_get_by_index(p_value, i), p_depth + 1));
			}
			return list;
		}
		case SENTRY_VALUE_TYPE_OBJECT: {
			if (p_depth > VARIANT_CONVERSION_MAX_DEPTH) {
				ERR_PRINT_ONCE("Sentry: Maximum Variant conversion depth reached!");
				return Dictionary();
			}

			Dictionary dict;
			struct Context {
				Dictionary *dict;
				int depth;
			} ctx{ &dict, p_depth };

			sentry_value_foreach_key_value(
					p_value,
					[](const char *p_key, sentry_value_t p_val, void *p_userdata) -> int {
						Context *c = static_cast<Context *>(p_userdata);
						(*c->dict)[String::utf8(p_key)] = sentry_value_to_variant(p_val, c->depth + 1);
						return 0;
					},
					&ctx);
			return dict;
		}
		default: {
			return Variant();
		}
	}
}

sentry_value_t strings_to_sentry_list(const PackedStringArray &p_strings) {
	sentry_value_t sentry_list = sentry_value_new_list();
	for (int i = 0; i < p_strings.size(); i++) {
		sentry_value_append(sentry_list, sentry_value_new_string(p_strings[i].utf8().get_data()));
	}
	return sentry_list;
}

sentry_value_t user_to_sentry_value(const Ref<SentryUser> &p_user) {
	if (p_user.is_null()) {
		return sentry_value_new_null();
	}
	sentry_value_t user_data = sentry_value_new_object();
	sentry_value_set_or_remove_string_by_key(user_data, "id", p_user->get_id());
	sentry_value_set_or_remove_string_by_key(user_data, "username", p_user->get_username());
	sentry_value_set_or_remove_string_by_key(user_data, "email", p_user->get_email());
	sentry_value_set_or_remove_string_by_key(user_data, "ip_address", p_user->get_ip_address());
	return user_data;
}

sentry_level_t level_to_native(sentry::Level p_level) {
	switch (p_level) {
		case sentry::Level::LEVEL_DEBUG:
			return SENTRY_LEVEL_DEBUG;
		case sentry::Level::LEVEL_INFO:
			return SENTRY_LEVEL_INFO;
		case sentry::Level::LEVEL_WARNING:
			return SENTRY_LEVEL_WARNING;
		case sentry::Level::LEVEL_ERROR:
			return SENTRY_LEVEL_ERROR;
		case sentry::Level::LEVEL_FATAL:
			return SENTRY_LEVEL_FATAL;
		default:
			ERR_FAIL_V_MSG(SENTRY_LEVEL_ERROR, "SentrySDK: Internal error - unexpected level value. Please open an issue.");
	}
}

sentry::Level native_to_level(sentry_level_t p_native_level) {
	switch (p_native_level) {
		case SENTRY_LEVEL_DEBUG:
			return sentry::Level::LEVEL_DEBUG;
		case SENTRY_LEVEL_INFO:
			return sentry::Level::LEVEL_INFO;
		case SENTRY_LEVEL_WARNING:
			return sentry::Level::LEVEL_WARNING;
		case SENTRY_LEVEL_ERROR:
			return sentry::Level::LEVEL_ERROR;
		case SENTRY_LEVEL_FATAL:
			return sentry::Level::LEVEL_FATAL;
		default:
			ERR_FAIL_V_MSG(sentry::Level::LEVEL_ERROR, "SentrySDK: Internal error - unexpected level value. Please open an issue.");
	}
}

CharString level_to_cstring(Level level) {
	switch (level) {
		case Level::LEVEL_DEBUG:
			return "debug";
		case Level::LEVEL_INFO:
			return "info";
		case Level::LEVEL_WARNING:
			return "warning";
		case Level::LEVEL_ERROR:
			return "error";
		case Level::LEVEL_FATAL:
			return "fatal";
		default:
			ERR_FAIL_V_MSG("error", "SentrySDK: Internal error - unexpected level value. Please open an issue.");
	}
}

Level cstring_to_level(const CharString &p_cstring) {
	if (strcmp(p_cstring.get_data(), "debug") == 0) {
		return Level::LEVEL_DEBUG;
	} else if (strcmp(p_cstring.get_data(), "info") == 0) {
		return Level::LEVEL_INFO;
	} else if (strcmp(p_cstring.get_data(), "warning") == 0) {
		return Level::LEVEL_WARNING;
	} else if (strcmp(p_cstring.get_data(), "error") == 0) {
		return Level::LEVEL_ERROR;
	} else if (strcmp(p_cstring.get_data(), "fatal") == 0) {
		return Level::LEVEL_FATAL;
	} else {
		ERR_FAIL_V_MSG(Level::LEVEL_ERROR, "SentrySDK: Internal error - unexpected level value. Please open an issue.");
	}
}

sentry_value_t variant_to_attribute_value(const Variant &p_value) {
	switch (p_value.get_type()) {
		case Variant::BOOL: {
			return sentry_value_new_bool((bool)p_value);
		} break;
		case Variant::INT: {
			return sentry_value_new_int64((int64_t)p_value);
		} break;
		case Variant::FLOAT: {
			return sentry_value_new_double((double)p_value);
		} break;
		default: {
			return sentry_value_new_string(p_value.stringify().utf8().get_data());
		} break;
	}
}

sentry_value_t variant_to_attribute(const Variant &p_value) {
	return sentry_value_new_attribute(variant_to_attribute_value(p_value), NULL);
}

sentry_value_t dictionary_to_attributes(const Dictionary &p_attributes) {
	if (p_attributes.is_empty()) {
		return sentry_value_new_null();
	}
	sentry_value_t rv = sentry_value_new_object();
	for (const Variant &key : p_attributes.keys()) {
		String name = key.stringify();
		ERR_CONTINUE_MSG(name.is_empty(), "Sentry: Can't set attribute with an empty name.");
		sentry_value_set_by_key(rv, name.utf8().get_data(),
				variant_to_attribute(p_attributes[key]));
	}
	return rv;
}

Variant sentry_value_get_attribute(sentry_value_t p_value, const String &p_name) {
	sentry_value_t attributes = sentry_value_get_by_key(p_value, "attributes");
	if (sentry_value_is_null(attributes)) {
		return Variant();
	}

	sentry_value_t attr = sentry_value_get_by_key(attributes, p_name.utf8().get_data());
	if (sentry_value_is_null(attr)) {
		return Variant();
	}

	sentry_value_t value = sentry_value_get_by_key(attr, "value");
	sentry_value_t type = sentry_value_get_by_key(attr, "type");
	const char *type_cstr = sentry_value_as_string(type);

	if (strcmp(type_cstr, "boolean") == 0) {
		return static_cast<bool>(sentry_value_is_true(value));
	} else if (strcmp(type_cstr, "integer") == 0) {
		return sentry_value_as_int64(value);
	} else if (strcmp(type_cstr, "double") == 0) {
		return sentry_value_as_double(value);
	} else if (strcmp(type_cstr, "string") == 0) {
		return String::utf8(sentry_value_as_string(value));
	} else {
		WARN_PRINT("Sentry: Unexpected native attribute type string \"" + String(type_cstr) + "\"");
		return Variant();
	}
}

void sentry_value_set_attribute(sentry_value_t p_native, const String &p_name, const Variant &p_value) {
	if (p_name.is_empty()) {
		return;
	}

	sentry_value_t attributes = sentry_value_get_by_key(p_native, "attributes");
	if (sentry_value_is_null(attributes)) {
		attributes = sentry_value_new_object();
		sentry_value_set_by_key(p_native, "attributes", attributes);
	}

	sentry_value_set_by_key(attributes,
			p_name.utf8().get_data(),
			variant_to_attribute(p_value));
}

void sentry_value_add_attributes(sentry_value_t p_native, const Dictionary &p_attributes) {
	sentry_value_t attributes = sentry_value_get_by_key(p_native, "attributes");
	if (sentry_value_is_null(attributes)) {
		attributes = sentry_value_new_object();
		sentry_value_set_by_key(p_native, "attributes", attributes);
	}

	const Array &keys = p_attributes.keys();
	for (int i = 0; i < keys.size(); i++) {
		const Variant &key = keys[i];
		sentry_value_set_by_key(attributes,
				key.stringify().utf8().get_data(),
				variant_to_attribute(p_attributes[key]));
	}
}

} // namespace sentry::native
