#include "cocoa_event.h"

#include "cocoa_util.h"

#include <godot_cpp/classes/os.hpp>

namespace sentry::cocoa {

String CocoaEvent::get_id() const {
	ERR_FAIL_NULL_V(cocoa_event, String());
	return string_from_objc(cocoa_event.eventId.sentryIdString);
}

void CocoaEvent::set_message(const String &p_message) {
	ERR_FAIL_NULL(cocoa_event);

	if (p_message.is_empty()) {
		cocoa_event.message = nil;
	} else {
		cocoa_event.message = [[SentryObjCMessage alloc] initWithFormatted:string_to_objc(p_message)];
	}
}

String CocoaEvent::get_message() const {
	ERR_FAIL_NULL_V(cocoa_event, String());

	if (cocoa_event.message) {
		return string_from_objc(cocoa_event.message.formatted);
	} else {
		return String();
	}
}

void CocoaEvent::set_timestamp(const Ref<SentryTimestamp> &p_timestamp) {
	ERR_FAIL_NULL(cocoa_event);

	if (p_timestamp.is_null()) {
		cocoa_event.timestamp = nil;
		return;
	}

	NSTimeInterval seconds = p_timestamp->get_microseconds_since_unix_epoch() * 0.000'001;

	cocoa_event.timestamp = [NSDate dateWithTimeIntervalSince1970:seconds];
}

Ref<SentryTimestamp> CocoaEvent::get_timestamp() const {
	ERR_FAIL_NULL_V(cocoa_event, Ref<SentryTimestamp>());

	if (cocoa_event.timestamp == nil) {
		return Ref<SentryTimestamp>();
	}

	NSTimeInterval seconds = [cocoa_event.timestamp timeIntervalSince1970];
	return SentryTimestamp::from_unix_time(seconds);
}

String CocoaEvent::get_platform() const {
	ERR_FAIL_NULL_V(cocoa_event, String());

	return string_from_objc(cocoa_event.platform);
}

void CocoaEvent::set_level(sentry::Level p_level) {
	ERR_FAIL_NULL(cocoa_event);

	cocoa_event.level = sentry_level_to_objc(p_level);
}

sentry::Level CocoaEvent::get_level() const {
	ERR_FAIL_NULL_V(cocoa_event, sentry::Level::LEVEL_ERROR);

	return sentry_level_from_objc(cocoa_event.level);
}

void CocoaEvent::set_logger(const String &p_logger) {
	ERR_FAIL_NULL(cocoa_event);

	cocoa_event.logger = string_to_objc_or_nil_if_empty(p_logger);
}

String CocoaEvent::get_logger() const {
	ERR_FAIL_NULL_V(cocoa_event, String());

	return string_from_objc(cocoa_event.logger);
}

void CocoaEvent::set_release(const String &p_release) {
	ERR_FAIL_NULL(cocoa_event);

	cocoa_event.releaseName = string_to_objc_or_nil_if_empty(p_release);
}

String CocoaEvent::get_release() const {
	ERR_FAIL_NULL_V(cocoa_event, String());

	return string_from_objc(cocoa_event.releaseName);
}

void CocoaEvent::set_dist(const String &p_dist) {
	ERR_FAIL_NULL(cocoa_event);

	cocoa_event.dist = string_to_objc_or_nil_if_empty(p_dist);
}

String CocoaEvent::get_dist() const {
	ERR_FAIL_NULL_V(cocoa_event, String());

	return string_from_objc(cocoa_event.dist);
}

void CocoaEvent::set_environment(const String &p_environment) {
	ERR_FAIL_NULL(cocoa_event);

	cocoa_event.environment = string_to_objc_or_nil_if_empty(p_environment);
}

String CocoaEvent::get_environment() const {
	ERR_FAIL_NULL_V(cocoa_event, String());

	return string_from_objc(cocoa_event.environment);
}

void CocoaEvent::set_tag(const String &p_key, const String &p_value) {
	ERR_FAIL_NULL(cocoa_event);

	NSString *k = string_to_objc(p_key);
	NSString *v = string_to_objc(p_value);

	NSMutableDictionary *mut_tags = [cocoa_event.tags mutableCopy] ?: [NSMutableDictionary dictionary];
	mut_tags[k] = v;
	cocoa_event.tags = mut_tags;
}

void CocoaEvent::remove_tag(const String &p_key) {
	ERR_FAIL_NULL(cocoa_event);

	if (cocoa_event.tags == nil) {
		return;
	}

	NSMutableDictionary *mut_tags = [cocoa_event.tags mutableCopy];
	[mut_tags removeObjectForKey:string_to_objc(p_key)];
	cocoa_event.tags = mut_tags.count > 0 ? mut_tags : nil;
}

String CocoaEvent::get_tag(const String &p_key) {
	ERR_FAIL_NULL_V(cocoa_event, String());

	if (cocoa_event.tags) {
		NSString *v = [cocoa_event.tags objectForKey:string_to_objc(p_key)];
		return string_from_objc(v);
	}
	return String();
}

void CocoaEvent::set_extra(const String &p_key, const Variant &p_value) {
	ERR_FAIL_NULL(cocoa_event);

	NSMutableDictionary *mut_extra = [cocoa_event.extra mutableCopy] ?: [NSMutableDictionary dictionary];
	mut_extra[string_to_objc(p_key)] = variant_to_objc(p_value);
	cocoa_event.extra = mut_extra;
}

void CocoaEvent::remove_extra(const String &p_key) {
	ERR_FAIL_NULL(cocoa_event);

	if (cocoa_event.extra == nil) {
		return;
	}

	NSMutableDictionary *mut_extra = [cocoa_event.extra mutableCopy];
	[mut_extra removeObjectForKey:string_to_objc(p_key)];
	cocoa_event.extra = mut_extra.count > 0 ? mut_extra : nil;
}

void CocoaEvent::set_user(const Ref<SentryUser> &p_user) {
	ERR_FAIL_NULL(cocoa_event);

	if (p_user.is_null()) {
		cocoa_event.user = nil;
		return;
	}

	SentryObjCUser *user = [[SentryObjCUser alloc] init];
	user.userId = string_to_objc_or_nil_if_empty(p_user->get_id());
	user.username = string_to_objc_or_nil_if_empty(p_user->get_username());
	user.email = string_to_objc_or_nil_if_empty(p_user->get_email());
	user.ipAddress = string_to_objc_or_nil_if_empty(p_user->get_ip_address());
	cocoa_event.user = user;
}

void CocoaEvent::set_fingerprint(const PackedStringArray &p_fingerprint) {
	ERR_FAIL_NULL(cocoa_event);

	if (p_fingerprint.is_empty()) {
		cocoa_event.fingerprint = nil;
		return;
	}

	cocoa_event.fingerprint = string_array_to_objc(p_fingerprint);
}

Dictionary CocoaEvent::get_context(const String &p_key) const {
	WARN_PRINT_ONCE("Sentry: SentryEvent.get_context() is not supported on this platform yet.");
	return Dictionary();
}

void CocoaEvent::set_context(const String &p_key, const Dictionary &p_value) {
	ERR_FAIL_NULL(cocoa_event);

	NSMutableDictionary *mut_contexts = [cocoa_event.context mutableCopy] ?: [NSMutableDictionary dictionary];
	mut_contexts[string_to_objc(p_key)] = dictionary_to_objc(p_value);
	cocoa_event.context = mut_contexts;
}

void CocoaEvent::merge_context(const String &p_key, const Dictionary &p_value) {
	if (p_value.is_empty()) {
		return;
	}

	ERR_FAIL_NULL(cocoa_event);

	NSMutableDictionary *mut_contexts = [cocoa_event.context mutableCopy] ?: [NSMutableDictionary dictionary];

	NSString *context_name = string_to_objc(p_key);

	NSDictionary *existing_context = [mut_contexts objectForKey:context_name];
	if (existing_context) {
		// If context exists, update it with new values.
		NSMutableDictionary *mut_exisiting_context = [existing_context mutableCopy];
		const Array &updated_keys = p_value.keys();
		for (int i = 0; i < updated_keys.size(); i++) {
			const Variant &key = updated_keys[i];
			mut_exisiting_context[string_to_objc(key.stringify())] = variant_to_objc(p_value[key]);
		}
		mut_contexts[context_name] = mut_exisiting_context;
	} else {
		// If context doesn't exist, just add it.
		mut_contexts[context_name] = dictionary_to_objc(p_value);
	}

	cocoa_event.context = mut_contexts;
}

void CocoaEvent::remove_context(const String &p_key) {
	WARN_PRINT_ONCE("Sentry: SentryEvent.remove_context() is not supported on this platform yet.");
}

void CocoaEvent::add_exception(const Exception &p_exception) {
	ERR_FAIL_NULL(cocoa_event);

	NSArray *frames = @[];
	if (!p_exception.frames.is_empty()) {
		NSMutableArray *mut_frames = [NSMutableArray arrayWithCapacity:p_exception.frames.size()];
		for (const StackFrame &frame : p_exception.frames) {
			SentryObjCFrame *cocoa_frame = [[SentryObjCFrame alloc] init];
			cocoa_frame.fileName = string_to_objc(frame.filename);
			cocoa_frame.function = string_to_objc(frame.function);
			cocoa_frame.lineNumber = int_to_objc(frame.lineno);
			cocoa_frame.inApp = bool_to_objc(frame.in_app);
			cocoa_frame.platform = string_to_objc(frame.platform);

			if (!frame.context_line.is_empty()) {
				cocoa_frame.contextLine = string_to_objc(frame.context_line);
				cocoa_frame.preContext = string_array_to_objc(frame.pre_context);
				cocoa_frame.postContext = string_array_to_objc(frame.post_context);
			}

			if (!frame.vars.is_empty()) {
				NSMutableDictionary *objc_vars = [NSMutableDictionary dictionaryWithCapacity:frame.vars.size()];
				for (const auto &var : frame.vars) {
					NSString *key = string_to_objc(var.first);
					id value = variant_to_objc(var.second);
					objc_vars[key] = value;
				}
				cocoa_frame.vars = objc_vars;
			}

			[mut_frames addObject:cocoa_frame];
		}
		frames = mut_frames;
	}

	SentryObjCStacktrace *stack_trace = [[SentryObjCStacktrace alloc] initWithFrames:frames
																		   registers:@{}];

	uint64_t thread_id = godot::OS::get_singleton()->get_thread_caller_id();
	bool is_main = godot::OS::get_singleton()->get_main_thread_id() == thread_id;

	SentryObjCThread *cocoa_thread = [[SentryObjCThread alloc] initWithThreadId:uint64_to_objc(thread_id)];
	cocoa_thread.stacktrace = stack_trace;
	cocoa_thread.crashed = [NSNumber numberWithBool:YES];
	cocoa_thread.current = [NSNumber numberWithBool:YES];
	cocoa_thread.isMain = bool_to_objc(is_main);

	NSMutableArray *mut_threads = [cocoa_event.threads mutableCopy] ?: [NSMutableArray array];
	[mut_threads addObject:cocoa_thread];
	cocoa_event.threads = mut_threads;

	SentryObjCException *cocoa_exception = [[SentryObjCException alloc] initWithValue:string_to_objc(p_exception.value)
																				 type:string_to_objc(p_exception.type)];
	cocoa_exception.threadId = uint64_to_objc(thread_id);
	NSMutableArray *mut_exceptions = [cocoa_event.exceptions mutableCopy] ?: [NSMutableArray array];
	[mut_exceptions addObject:cocoa_exception];
	cocoa_event.exceptions = mut_exceptions;
}

int CocoaEvent::get_exception_count() const {
	ERR_FAIL_NULL_V(cocoa_event, 0);

	if (cocoa_event.exceptions == nil) {
		return 0;
	}
	return (int)cocoa_event.exceptions.count;
}

void CocoaEvent::set_exception_value(int p_index, const String &p_value) {
	ERR_FAIL_NULL(cocoa_event);

	if (cocoa_event.exceptions == nil || p_index < 0 || p_index >= cocoa_event.exceptions.count) {
		WARN_PRINT("Sentry: Exception with index " + itos(p_index) + " not found.");
		return;
	}
	cocoa_event.exceptions[p_index].value = string_to_objc(p_value);
}

String CocoaEvent::get_exception_value(int p_index) const {
	ERR_FAIL_NULL_V(cocoa_event, String());

	if (cocoa_event.exceptions == nil || p_index < 0 || p_index >= cocoa_event.exceptions.count) {
		return String();
	}
	return string_from_objc(cocoa_event.exceptions[p_index].value);
}

bool CocoaEvent::is_crash() const {
	ERR_FAIL_NULL_V(cocoa_event, false);

	for (SentryObjCException *exception in cocoa_event.exceptions) {
		if (exception.mechanism != nil) {
			return true;
		}
	}
	return false;
}

String CocoaEvent::to_json() const {
	ERR_FAIL_NULL_V(cocoa_event, String());

	SentryObjCEnvelopeItem *item = [[SentryObjCEnvelopeItem alloc] initWithEvent:cocoa_event];
	ERR_FAIL_NULL_V_MSG(item.data, String(), "Sentry: Failed to serialize event to JSON.");

	return String::utf8((const char *)item.data.bytes, item.data.length);
}

Ref<SentryEvent> CocoaEvent::wrap(SentryObjCEvent *p_cocoa_event) {
	CocoaEvent *impl = memnew(CocoaEvent(p_cocoa_event));
	return Ref<SentryEvent>(memnew(SentryEvent(impl)));
}

CocoaEvent::CocoaEvent() :
		cocoa_event([[SentryObjCEvent alloc] init]) {
}

CocoaEvent::CocoaEvent(SentryObjCEvent *p_cocoa_event) :
		cocoa_event(p_cocoa_event) {
}

CocoaEvent::~CocoaEvent() {
	cocoa_event = nil;
}

} // namespace sentry::cocoa
