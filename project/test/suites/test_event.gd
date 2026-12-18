extends SentryTestSuite
## Basic tests for the SentryEvent class.


## Test string properties accessors and UTF-8 encoding preservation.
@warning_ignore("unused_parameter")
func test_string_properties_and_utf8(property: String, test_parameters := [
		["message"],
		["logger"],
		["release"],
		["dist"],
		["environment"],
]) -> void:
	var event := SentryEvent.new()
	event.set(property, "Hello, World!")
	assert_str(event.get(property)).is_equal("Hello, World!")
	event.set(property, "Hello 世界! 👋")
	assert_str(event.get(property)).is_equal("Hello 世界! 👋")


## SentryEvent.id should not be empty on event creation.
func test_event_id_not_empty() -> void:
	var event := SentryEvent.new()
	assert_str(event.id).is_not_empty()


## SentryEvent.level should be set to the specified value.
func test_event_level() -> void:
	var event := SentryEvent.new()
	for l in [SentrySDK.LEVEL_DEBUG, SentrySDK.LEVEL_INFO, SentrySDK.LEVEL_WARNING, SentrySDK.LEVEL_ERROR, SentrySDK.LEVEL_FATAL]:
		event.level = l
		assert_int(event.level).is_equal(l)


## SentryEvent.timestamp should not be empty on event creation, and setter should update it.
func test_event_timestamp() -> void:
	var event := SentryEvent.new()

	# Test that timestamp is not null on creation
	assert_object(event.timestamp).is_not_null()

	# Test assigning a custom timestamp from microseconds
	var custom_timestamp := SentryTimestamp.from_microseconds_since_unix_epoch(1612325106123456)
	event.timestamp = custom_timestamp
	# NOTE: Millisecond precision on Android
	assert_int(event.timestamp.microseconds_since_unix_epoch).is_between(1612325106123000, 1612325106123456)

	# Test assigning timestamp from current time
	var current_timestamp := SentryTimestamp.from_unix_time(Time.get_unix_time_from_system())
	event.timestamp = current_timestamp
	assert_int(event.timestamp.microseconds_since_unix_epoch).is_between(
		current_timestamp.microseconds_since_unix_epoch - (current_timestamp.microseconds_since_unix_epoch % 1000), # remove microseconds data
		current_timestamp.microseconds_since_unix_epoch
	)

	# Test assigning parsed RFC3339 timestamp
	var parsed_timestamp := SentryTimestamp.parse_rfc3339("2021-02-03T04:05:06.123456789Z")
	event.timestamp = parsed_timestamp
	assert_int(event.timestamp.microseconds_since_unix_epoch).is_between(1612325106123000, 1612325106123456)


## SentryEvent.set_tag() should set tag to the specified value, remove_tag() should unset it.
func test_event_tags() -> void:
	var event := SentryEvent.new()
	assert_str(event.get_tag("test_tag")).is_empty()
	event.set_tag("test_tag", "test_value")
	assert_str(event.get_tag("test_tag")).is_equal("test_value")
	event.remove_tag("test_tag")
	assert_str(event.get_tag("test_tag")).is_empty()
	event.set_tag("test_utf8", "Hello 世界! 👋")
	assert_str(event.get_tag("test_utf8")).is_equal("Hello 世界! 👋")


## SentryEvent context accessors should support reading, setting, merging, and removing contexts.
func test_event_contexts(
		_do_skip = OS.get_name() in ["Android", "macOS", "iOS"],
		_skip_reason = "get_context and remove_context are only supported on Windows, Linux, and Web") -> void:
	var event := SentryEvent.new()
	assert_dict(event.get_context("missing")).is_empty()

	event.set_context("character", {
		"name": "Mighty Fighter",
		"level": 70,
		"ratio": 0.5,
		"active": true,
		"nullable": null,
		"items": ["sword", "shield"],
		"stats": {"hp": 100},
		"utf8": "Hello 世界! 👋",
	})

	var ctx := event.get_context("character")
	assert_str(ctx["name"]).is_equal("Mighty Fighter")
	assert_int(ctx["level"]).is_equal(70)
	assert_float(ctx["ratio"]).is_equal_approx(0.5, 0.001)
	assert_bool(ctx["active"]).is_true()
	assert_that(ctx["nullable"]).is_null()
	assert_array(ctx["items"]).is_equal(["sword", "shield"])
	assert_dict(ctx["stats"]).is_equal({"hp": 100})
	assert_str(ctx["utf8"]).is_equal("Hello 世界! 👋")

	# Mutating the returned dictionary must not affect the event until set_context() is called.
	ctx["level"] = 999
	assert_int(event.get_context("character")["level"]).is_equal(70)

	# merge_context() should update existing keys, add new keys, and preserve untouched keys.
	event.merge_context("character", {
		"name": "Spartan",
		"level": 71,
		"class": "warrior",
	})
	var merged := event.get_context("character")
	assert_str(merged["name"]).is_equal("Spartan")
	assert_int(merged["level"]).is_equal(71)
	assert_str(merged["class"]).is_equal("warrior")
	assert_dict(merged["stats"]).is_equal({"hp": 100})

	# merge_context() on a non-existent key should create it; empty dictionary should be a no-op.
	event.merge_context("empty_merge", {})
	assert_dict(event.get_context("empty_merge")).is_empty()
	event.merge_context("quest", {"id": "main_1"})
	assert_dict(event.get_context("quest")).is_equal({"id": "main_1"})

	# remove_context() should remove only the targeted context.
	event.remove_context("character")
	assert_dict(event.get_context("character")).is_empty()
	assert_dict(event.get_context("quest")).is_equal({"id": "main_1"})

	# Removing a non-existent context should be a safe no-op.
	event.remove_context("non_existent")


## SentryEvent.is_crash() should return false on a custom-created event.
func test_event_is_crash() -> void:
	var event := SentryEvent.new()
	assert_bool(event.is_crash()).is_false()


## SentrySDK.capture_event() should return a non-empty event ID, which must match the ID returned by the get_last_event_id() call.
func test_capture_event() -> void:
	# Ensure events are not discarded.
	SentrySDK._set_before_send(func(ev): return ev)

	var event := SentryEvent.new()
	var event_id := SentrySDK.capture_event(event)

	assert_str(event_id).is_not_empty()
	assert_str(event_id).is_equal(event.id)
	assert_str(SentrySDK.get_last_event_id()).is_not_empty()
	assert_str(event_id).is_equal(SentrySDK.get_last_event_id())


## SentrySDK.capture_event() should return a nil event ID if the event is discarded in before_send.
func test_capture_event_discarded(
		_do_skip = OS.get_name() == "Web",
		_skip_reason = "JS SDK returns a freshly generated ID before before_send runs") -> void:
	SentrySDK._set_before_send(func(_ev): return null)

	var event := SentryEvent.new()
	var event_id := SentrySDK.capture_event(event)

	# The nil ID is dashed in the native layer and undashed on Android and Apple platforms.
	assert_str(event_id.replace("-", "")).is_equal("00000000000000000000000000000000")
	assert_str(event_id).is_not_equal(event.id)


func test_deprecated_factory_compatibility() -> void:
	var event: SentryEvent = SentrySDK.create_event()
	assert_str(event.get_class()).is_equal("SentryEvent")
	assert_str(event.id).is_not_empty()
	event.message = "Created with the compatibility factory"
	var json: String = await capture_event_and_get_json(event)
	assert_str(json).contains(event.message)
