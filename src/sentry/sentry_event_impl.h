#pragma once

#include "sentry/castable.h"
#include "sentry/sentry_event.h"

namespace sentry {

// Lifetime governed by the Godot-facing SentryEvent.
class SentryEventImpl : public Castable {
	SENTRY_CASTABLE(SentryEventImpl, Castable);

public:
	using StackFrame = SentryEvent::StackFrame;
	using Exception = SentryEvent::Exception;

	virtual String get_id() const = 0;

	virtual void set_message(const String &p_message) = 0;
	virtual String get_message() const = 0;

	virtual void set_timestamp(const Ref<SentryTimestamp> &p_timestamp) = 0;
	virtual Ref<SentryTimestamp> get_timestamp() const = 0;

	virtual String get_platform() const = 0;

	virtual void set_level(sentry::Level p_level) = 0;
	virtual sentry::Level get_level() const = 0;

	virtual void set_logger(const String &p_logger) = 0;
	virtual String get_logger() const = 0;

	virtual void set_release(const String &p_release) = 0;
	virtual String get_release() const = 0;

	virtual void set_dist(const String &p_dist) = 0;
	virtual String get_dist() const = 0;

	virtual void set_environment(const String &p_environment) = 0;
	virtual String get_environment() const = 0;

	virtual void set_tag(const String &p_key, const String &p_value) = 0;
	virtual void remove_tag(const String &p_key) = 0;
	virtual String get_tag(const String &p_key) = 0;

	virtual void set_extra(const String &p_key, const Variant &p_value) = 0;
	virtual void remove_extra(const String &p_key) = 0;

	virtual void set_user(const Ref<SentryUser> &p_user) = 0;

	virtual void set_fingerprint(const PackedStringArray &p_fingerprint) = 0;

	virtual Dictionary get_context(const String &p_key) const = 0;
	virtual void set_context(const String &p_key, const Dictionary &p_value) = 0;
	virtual void merge_context(const String &p_key, const Dictionary &p_value) = 0;
	virtual void remove_context(const String &p_key) = 0;

	virtual void add_exception(const Exception &p_exception) = 0;

	virtual int get_exception_count() const = 0;
	virtual void set_exception_value(int p_index, const String &p_value) = 0;
	virtual String get_exception_value(int p_index) const = 0;

	virtual bool is_crash() const = 0;

	virtual String to_json() const = 0;

	SentryEventImpl() = default;
	SentryEventImpl(const SentryEventImpl &) = delete;
	SentryEventImpl &operator=(const SentryEventImpl &) = delete;

	virtual ~SentryEventImpl() = default;
};

} // namespace sentry
