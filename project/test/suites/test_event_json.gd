extends SentryTestSuite
## Deep validation of event JSON structures using JSONAssert.


func test_event_json_has_required_attributes() -> void:
	var json: String = await capture_event_and_get_json(SentryEvent.new())

	assert_json(json).describe("Required attributes exist") \
		.at("/") \
		.must_contain("event_id") \
		.must_contain("timestamp") \
		.must_contain("platform") \
		.verify()


func test_event_json_has_proper_event_id() -> void:
	var json: String = await capture_event_and_get_json(SentryEvent.new())

	assert_json(json).describe("event_id is 32-char hex") \
		.at("/event_id") \
		.is_string() \
		.either() \
			.has_size(32) \
		.or_else() \
			.has_size(36) \
		.end() \
		.must_satisfy("valid UUID", func(candidate) -> bool:
			for chr in candidate:
				if not chr in "0123456789abcdef-":
					return false
			return true) \
		.verify()


func test_event_json_has_proper_timestamp() -> void:
	var json: String = await capture_event_and_get_json(SentryEvent.new())

	var rfc3339_regex := RegEx.create_from_string(
		"^(?:[0-9]{4}-[0-9]{2}-[0-9]{2})T(?:[0-9]{2}:[0-9]{2}:[0-9]{2})(?:\\.[0-9]+)?(?:Z|[\\+\\-][0-9]{2}:[0-9]{2})$")

	assert_json(json).describe("event.timestamp is RFC3339-formatted string or number") \
		.at("/timestamp") \
		.either() \
			.is_number() \
		.or_else() \
			.is_string() \
			.must_match_regex(rfc3339_regex) \
		.end() \
		.verify()


func test_event_json_has_proper_platform() -> void:
	var json: String = await capture_event_and_get_json(SentryEvent.new())

	assert_json(json).describe("event.platform is non-empty string") \
		.at("/platform") \
		.is_string() \
		.is_not_empty() \
		.verify()

	assert_json(json).describe("check platform") \
		.at("/platform") \
		.must_satisfy("event.platform value",
			func(candidate) -> bool:
				if candidate is not String:
					return false
				match OS.get_name():
					"Windows", "Linux":
						return candidate == "native"
					"macOS", "iOS":
						return candidate == "cocoa"
					"Android":
						return candidate == "java"
					"Web":
						return candidate == "javascript"
					_:
						return false
				) \
		.verify()


func test_event_json_optional_attributes() -> void:
	var event := SentryEvent.new()
	event.level = SentrySDK.LEVEL_WARNING
	event.logger = "test-logger"
	event.release = "my-game@1.0.0"
	event.dist = "test-dist"
	event.environment = "testing"

	var json: String = await capture_event_and_get_json(event)

	assert_json(json).describe("Optional attributes are present with correct values") \
		.at("/") \
		.must_contain("level", "warning") \
		.must_contain("logger", "test-logger") \
		.must_contain("release", "my-game@1.0.0") \
		.must_contain("dist", "test-dist") \
		.must_contain("environment", "testing") \
		.verify()


func test_event_json_message_interface() -> void:
	var event := SentryEvent.new()
	event.message = "Test event message"

	var json: String = await capture_event_and_get_json(event)

	assert_json(json).describe("Message interface structure") \
		.at("/message") \
		.either() \
			.is_object() \
			.must_contain("formatted", "Test event message") \
		.or_else() \
			.must_be("Test event message") \
		.end() \
		.verify()


func test_event_json_with_capture_message() -> void:
	SentrySDK.capture_message("Nobody expects the Spanish Inquisition!", SentrySDK.LEVEL_WARNING)

	var json: String = await wait_for_captured_event_json()

	assert_json(json).describe("Message interface structure") \
		.at("/") \
		.either() \
			.must_contain("message/formatted", "Nobody expects the Spanish Inquisition!") \
		.or_else() \
			.must_contain("message", "Nobody expects the Spanish Inquisition!") \
		.end() \
		.verify()

	assert_json(json).describe("Event has correct level") \
		.at("/").must_contain("level", "warning").verify()


func test_event_json_with_event_tags() -> void:
	var event := SentryEvent.new()
	event.set_tag("game_mode", "survival")
	event.set_tag("level_type", "procedural")

	var json: String = await capture_event_and_get_json(event)

	assert_json(json).describe("Contains proper tags structure") \
		.at("/") \
		.must_contain("tags") \
		.is_not_empty() \
		.at("tags") \
		.must_contain("game_mode", "survival") \
		.must_contain("level_type", "procedural") \
		.verify()


func test_event_json_with_event_extras() -> void:
	var event := SentryEvent.new()
	event.set_extra("score", 10)
	event.set_extra("player", {
		"name": "Mighty Fighter",
		"items": ["sword", "shield"],
	})
	event.set_extra("score", 20)

	var json := event.to_json()

	assert_json(json).describe("Extra values are serialized and overwritten by key") \
		.at("/extra") \
		.is_object() \
		.must_contain("score", 20) \
		.must_contain("player", {"name": "Mighty Fighter", "items": ["sword", "shield"]}) \
		.verify()

	event.remove_extra("score")
	json = event.to_json()

	assert_json(json).describe("Removed extra is omitted while other extras remain") \
		.at("/extra") \
		.must_not_contain("score") \
		.must_contain("player", {"name": "Mighty Fighter", "items": ["sword", "shield"]}) \
		.verify()
	
	event.set_extra("score", null)
	event.set_extra("player", {
		"name": "Mighty Fighter",
		"items": null,
	})
	json = event.to_json()

	assert_json(json).describe("Top-level null removes only that extra") \
		.at("/extra") \
		.is_object() \
		.must_not_contain("score") \
		.must_contain("player") \
		.verify()

	# TODO: sentry-cocoa converts nested NSNull to "<null>". Remove the branching when fixed.
	assert_json(json).describe("Nested null is preserved") \
		.at("/extra/player/items") \
		.either() \
			.is_null() \
		.or_else() \
			.must_be("<null>") \
		.end() \
		.verify()


func test_event_json_with_global_tags() -> void:
	SentrySDK.set_tag("game_mode", "survival")
	SentrySDK.set_tag("level_type", "procedural")

	var json: String = await capture_event_and_get_json(SentryEvent.new())

	assert_json(json).describe("Contains proper tags structure") \
		.at("/") \
		.must_contain("tags") \
		.is_not_empty() \
		.at("tags") \
		.must_contain("game_mode", "survival") \
		.must_contain("level_type", "procedural") \
		.verify()


## SentryEvent.set_context() should attach the context to the event object.
func test_event_json_with_event_context() -> void:
	var event := SentryEvent.new()
	event.set_context("character", {
		"name": "Mighty Fighter",
		"age": 19,
		"resistances": {
			"fire": true,
			"cold": false,
		},
	})

	var json := event.to_json()

	assert_json(json).describe("Event contains the context set via set_context()") \
		.at("/contexts/character") \
		.is_object() \
		.must_contain("name", "Mighty Fighter") \
		.must_contain("age", 19) \
		.verify()

	assert_json(json).describe("Nested context values are preserved") \
		.at("/contexts/character/resistances") \
		.is_object() \
		.must_contain("fire", true) \
		.must_contain("cold", false) \
		.verify()


## SentryEvent.get_context() should return a copy of the context dictionary.
func test_event_json_context_get(
		_do_skip = OS.get_name() in ["Android", "macOS", "iOS"],
		_skip_reason = "get_context is only supported on Windows, Linux, and Web") -> void:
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


## SentryEvent.remove_context() should omit removed context from serialized JSON.
func test_event_json_context_remove(
		_do_skip = OS.get_name() in ["Android", "macOS", "iOS"],
		_skip_reason = "remove_context is only supported on Windows, Linux, and Web") -> void:
	var event := SentryEvent.new()
	event.set_context("character", {
		"name": "Mighty Fighter",
	})
	event.set_context("temporary", {
		"flag": true,
	})
	event.remove_context("temporary")
	assert_dict(event.get_context("temporary")).is_empty()

	# Removing a missing key should be a safe no-op.
	event.remove_context("non_existent")

	var json := event.to_json()

	assert_json(json).describe("Untouched context remains present") \
		.at("/contexts/character") \
		.is_object() \
		.must_contain("name", "Mighty Fighter") \
		.verify()

	assert_json(json).describe("Removed context is absent from event JSON") \
		.at("/contexts") \
		.must_not_contain("temporary") \
		.verify()


## SentryEvent context accessors should work inside before_send.
func test_event_json_context_accessors_in_before_send(
		_do_skip = OS.get_name() in ["Android", "macOS", "iOS"],
		_skip_reason = "get_context and remove_context are only supported on Windows, Linux, and Web") -> void:
	var observed := {}
	SentrySDK._set_before_send(func(ev: SentryEvent) -> SentryEvent:
		observed["godot_engine"] = ev.get_context("godot_engine")
		var eng := ev.get_context("godot_engine")
		eng["custom_field"] = "from_get_set"
		ev.set_context("godot_engine", eng)
		ev.remove_context("environment")
		return _before_send(ev))

	var event := SentryEvent.new()
	var json: String = await capture_event_and_get_json(event)

	assert_dict(observed.get("godot_engine", {})).is_not_empty()

	assert_json(json).describe("Context updated via get_context + set_context in before_send") \
		.at("/contexts/godot_engine") \
		.is_object() \
		.must_contain("custom_field", "from_get_set") \
		.verify()

	assert_json(json).describe("Context removed via remove_context in before_send") \
		.at("/contexts") \
		.must_not_contain("environment") \
		.verify()


## SentryEvent.set_fingerprint() should set the grouping fingerprint on the event.
func test_event_json_with_event_fingerprint() -> void:
	var event := SentryEvent.new()
	event.set_fingerprint(PackedStringArray(["my-grouping", "custom-key"]))

	var json := event.to_json()

	assert_json(json).describe("Fingerprint is stored as an ordered array") \
		.at("/fingerprint") \
		.is_array() \
		.has_size(2) \
		.must_contain("/0", "my-grouping") \
		.must_contain("/1", "custom-key") \
		.verify()


## SentryEvent.set_fingerprint() with an empty array should clear the fingerprint.
func test_event_fingerprint_cleared_with_empty_array() -> void:
	var event := SentryEvent.new()
	event.set_fingerprint(PackedStringArray(["temporary"]))
	event.set_fingerprint(PackedStringArray())

	var json := event.to_json()

	assert_json(json).describe("Fingerprint is removed when cleared") \
		.at("/") \
		.must_not_contain("fingerprint") \
		.verify()


## SentryEvent.set_user() should attach user data to the event object.
func test_event_json_with_event_user() -> void:
	var user := SentryUser.new()
	user.id = "player_12345"
	user.username = "TestPlayer"
	user.email = "testplayer@game.com"
	user.ip_address = "{{auto}}"

	var event := SentryEvent.new()
	event.set_user(user)

	var json := event.to_json()

	assert_json(json).describe("Event contains the user data set via set_user()") \
		.at("/user") \
		.is_object() \
		.must_contain("id", "player_12345") \
		.must_contain("username", "TestPlayer") \
		.must_contain("email", "testplayer@game.com") \
		.must_contain("ip_address", "{{auto}}") \
		.verify()


## SentryEvent.set_user() with null should remove user data from the event.
func test_event_user_removed_with_null() -> void:
	var user := SentryUser.new()
	user.id = "player_12345"

	var event := SentryEvent.new()
	event.set_user(user)
	event.set_user(null)

	var json := event.to_json()

	assert_json(json).describe("User data is removed when set to null") \
		.at("/") \
		.must_not_contain("user") \
		.verify()


func test_event_json_attributes_with_utf8_encoding() -> void:
	var event := SentryEvent.new()
	event.message = "Hello 世界! 👋"
	event.logger = "Hello 世界! 👋"
	event.release = "Hello 世界! 👋"
	event.dist = "Hello 世界! 👋"
	event.environment = "Hello 世界! 👋"
	event.set_tag("tag1", "Hello 世界! 👋")
	SentrySDK.set_tag("global-tag1", "Hello 世界! 👋")
	SentrySDK.set_context("greetings", {"Hello, World! 👋": "Hello 世界! 👋"})
	SentrySDK.add_breadcrumb(SentryBreadcrumb.create("Hello 世界! 👋"))

	var json: String = await capture_event_and_get_json(event)

	assert_json(json).describe("Attributes preserve UTF-8 data") \
		.at("/") \
		.must_contain("logger", "Hello 世界! 👋") \
		.must_contain("release", "Hello 世界! 👋") \
		.must_contain("dist", "Hello 世界! 👋") \
		.must_contain("environment", "Hello 世界! 👋") \
		.verify()

	assert_json(json).describe("Message preserves UTF-8 data") \
		.at("/") \
		.either() \
			.must_contain("message/formatted", "Hello 世界! 👋") \
		.or_else() \
			.must_contain("message", "Hello 世界! 👋") \
		.end() \
		.verify()

	assert_json(json).describe("Tags preserve UTF-8 data") \
		.at("/tags") \
		.must_contain("tag1", "Hello 世界! 👋") \
		.must_contain("global-tag1", "Hello 世界! 👋") \
		.verify()

	assert_json(json).describe("Contexts preserve UTF-8 data") \
		.at("/contexts") \
		.must_contain("greetings", {"Hello, World! 👋": "Hello 世界! 👋"}) \
		.verify()


func test_capture_message_with_utf8() -> void:
	SentrySDK.capture_message("Hello 世界! 👋")

	var json: String = await wait_for_captured_event_json()

	assert_json(json).describe("Message preserves UTF-8 data") \
		.at("/") \
		.either() \
			.must_contain("message/formatted", "Hello 世界! 👋") \
		.or_else() \
			.must_contain("message", "Hello 世界! 👋") \
		.end() \
		.verify()


func test_event_json_level_attribute() -> void:
	var expected_levels: PackedStringArray

	expected_levels.append("debug")
	SentrySDK.capture_message("Test level", SentrySDK.LEVEL_DEBUG)
	await assert_signal(self).is_emitted("event_captured")

	expected_levels.append("info")
	SentrySDK.capture_message("Test level", SentrySDK.LEVEL_INFO)
	await assert_signal(self).is_emitted("event_captured")

	expected_levels.append("warning")
	SentrySDK.capture_message("Test level", SentrySDK.LEVEL_WARNING)
	await assert_signal(self).is_emitted("event_captured")

	expected_levels.append("error")
	SentrySDK.capture_message("Test level", SentrySDK.LEVEL_ERROR)
	await assert_signal(self).is_emitted("event_captured")

	expected_levels.append("fatal")
	SentrySDK.capture_message("Test level", SentrySDK.LEVEL_FATAL)
	await assert_signal(self).is_emitted("event_captured")

	for i in captured_events.size():
		var json: String = captured_events[i]
		var expected_level: String = expected_levels[i]
		assert_json(json).describe("Verify level of event #" + str(i)) \
			.at("/level") \
			.is_string() \
			.is_not_empty() \
			.must_be(expected_level) \
			.verify()


# NOTE: JS SDK adds SDK info after beforeSend; therefore, skip this test in Web builds.
func test_event_json_sdk_interface(_do_skip = OS.get_name() == "Web") -> void:
	var json: String = await capture_event_and_get_json(SentryEvent.new())

	assert_json(json).describe("SDK metadata present") \
		.at("/sdk").is_object().is_not_empty().verify()

	assert_json(json).describe("Has SDK name that follows sentry.*.godot pattern") \
		.at("/sdk/name") \
		.is_string() \
		.is_not_empty() \
		.must_begin_with("sentry.") \
		.must_end_with(".godot") \
		.verify()

	var version_regex := RegEx.create_from_string(r"^\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?(?:\+[0-9A-Za-z.-]+)?$")
	assert_json(json).describe("Has SDK version with semantic versioning format") \
		.at("/sdk/version") \
		.is_string() \
		.is_not_empty() \
		.must_match_regex(version_regex) \
		.verify()
