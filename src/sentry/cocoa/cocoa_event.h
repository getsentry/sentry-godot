#pragma once

#include "sentry/cocoa/cocoa_includes.h"
#include "sentry/sentry_event_impl.h"

namespace sentry::cocoa {

class CocoaEvent : public SentryEventImpl {
	SENTRY_CASTABLE(CocoaEvent, SentryEventImpl);

private:
	SentryObjCEvent *cocoa_event = nullptr;

public:
	_FORCE_INLINE_ SentryObjCEvent *get_cocoa_event() const { return cocoa_event; }

	virtual String get_id() const override;

	virtual void set_message(const String &p_message) override;
	virtual String get_message() const override;

	virtual void set_timestamp(const Ref<SentryTimestamp> &p_timestamp) override;
	virtual Ref<SentryTimestamp> get_timestamp() const override;

	virtual String get_platform() const override;

	virtual void set_level(sentry::Level p_level) override;
	virtual sentry::Level get_level() const override;

	virtual void set_logger(const String &p_logger) override;
	virtual String get_logger() const override;

	virtual void set_release(const String &p_release) override;
	virtual String get_release() const override;

	virtual void set_dist(const String &p_dist) override;
	virtual String get_dist() const override;

	virtual void set_environment(const String &p_environment) override;
	virtual String get_environment() const override;

	virtual void set_tag(const String &p_key, const String &p_value) override;
	virtual void remove_tag(const String &p_key) override;
	virtual String get_tag(const String &p_key) override;

	virtual void set_extra(const String &p_key, const Variant &p_value) override;
	virtual void remove_extra(const String &p_key) override;

	virtual void set_user(const Ref<SentryUser> &p_user) override;

	virtual void set_fingerprint(const PackedStringArray &p_fingerprint) override;

	virtual Dictionary get_context(const String &p_key) const override;
	virtual void set_context(const String &p_key, const Dictionary &p_value) override;
	virtual void merge_context(const String &p_key, const Dictionary &p_value) override;
	virtual void remove_context(const String &p_key) override;

	virtual void add_exception(const Exception &p_exception) override;

	virtual int get_exception_count() const override;
	virtual void set_exception_value(int p_index, const String &p_value) override;
	virtual String get_exception_value(int p_index) const override;

	virtual bool is_crash() const override;

	virtual String to_json() const override;

	static Ref<SentryEvent> wrap(SentryObjCEvent *p_cocoa_event);

	CocoaEvent(SentryObjCEvent *p_cocoa_event);
	CocoaEvent();
	virtual ~CocoaEvent() override;
};

} // namespace sentry::cocoa
