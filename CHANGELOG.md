# Changelog

## Unreleased (3.0.0-beta.2)

### Features

- Android: Add experimental Session Replay, which captures gameplay footage and sends it to Sentry. Session Replay is disabled by default and can be enabled through `SentryOptions.experimental.session_replay` or Project Settings under Sentry > Experimental > Session Replay ([#1196](https://github.com/getsentry/sentry-godot/pull/1196))

## 3.0.0-beta.1

### Breaking changes

- Windows/Linux: The addon package no longer includes crash handlers, the crash reporter, or debug symbols. They ship as separate component zips on the release. To keep native crash reporting, install the crash handlers component ([#1140](https://github.com/getsentry/sentry-godot/pull/1140))
- Windows/Linux: Use the native crash backend by default. ([#1161](https://github.com/getsentry/sentry-godot/pull/1161))
  - To keep using Crashpad in exported games, select Crashpad under Sentry > Crash Backend in the export preset.
- Remove the deprecated `SentrySDK.create_event()`. Use `SentryEvent.new()` instead ([#1183](https://github.com/getsentry/sentry-godot/pull/1183))
- Remove deprecated options. Project Settings are migrated automatically. ([#1182](https://github.com/getsentry/sentry-godot/pull/1182))
  - `SentryOptions.enable_logs`: Logs are always enabled. They are sent when you use `SentrySDK.logger` or set `godot_logger.log_mask`. To drop logs, return `null` from `before_send_log`.
  - `SentryOptions.enable_metrics` and `SentryExperimental.enable_metrics`: Metrics are always enabled. They are sent when you use `SentrySDK.metrics`. To drop metrics, return `null` from `before_send_metric`.
  - `SentryExperimental.before_send_metric`: Use `SentryOptions.before_send_metric` instead.
  - `SentryOptions.app_hang_tracking`: Use `enable_app_hang_tracking` instead.
  - `SentryOptions.app_hang_timeout_sec`: Use `app_hang_timeout_ms` instead.
  - `SentryOptions.logger_*` options: Use the matching options in `SentryOptions.godot_logger` instead:
    - `logger_enabled` → `godot_logger.enabled`
    - `logger_include_source` → `godot_logger.include_source_context`
    - `logger_include_variables` → `godot_logger.include_variables`
    - `logger_event_mask` → `godot_logger.event_mask`
    - `logger_breadcrumb_mask` → `godot_logger.breadcrumb_mask`
    - `logger_log_mask` → `godot_logger.log_mask`
    - `logger_limits` → `godot_logger.limits`
  - `SentryOptions.logger_messages_as_breadcrumbs`: Set the `MASK_MESSAGE` flag in `godot_logger.breadcrumb_mask` instead.
  - `SentryOptions.experimental` and the `SentryExperimental` class: Removed, as they have no options left.
  - .NET: `SentryGodotOptions.EnableLogs` and `EnableMetrics`: Logs and metrics are always enabled. To drop them, return `null` from `SetBeforeSendLog` or `SetBeforeSendMetric`, respectively.
- .NET: Remove the deprecated `SentrySdk.PauseSession()`, `ResumeSession()`, `CaptureSession()`, `IsSessionActive`, and `EndSession(status)` overload. Use `StartSession()` and `EndSession()` instead ([#1184](https://github.com/getsentry/sentry-godot/pull/1184))

### Features

- Add a dialog to install, update, and remove SDK components, such as crash handlers and the crash reporter, from the editor at Project > Tools > Sentry > Manage Components ([#1143](https://github.com/getsentry/sentry-godot/pull/1143))
- Add a wizard to guide users through first-time setup of the SDK ([#1160](https://github.com/getsentry/sentry-godot/pull/1160))

### Dependencies

- Bump Native SDK from v0.17.8 to v1.0.0-beta.2
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#100-beta2)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.17.8...1.0.0-beta.2)

## Unreleased (3.0.0-beta.1)

### Breaking changes

- Windows/Linux: The addon package no longer includes crash handlers, the crash reporter, or debug symbols. They ship as separate component zips on the release. To keep native crash reporting, install the crash handlers component ([#1140](https://github.com/getsentry/sentry-godot/pull/1140))
- Windows/Linux: Use the native crash backend by default. ([#1161](https://github.com/getsentry/sentry-godot/pull/1161))
  - To keep using Crashpad in exported games, select Crashpad under Sentry > Crash Backend in the export preset.
- Remove the deprecated `SentrySDK.create_event()`. Use `SentryEvent.new()` instead ([#1183](https://github.com/getsentry/sentry-godot/pull/1183))
- Remove deprecated options. Project Settings are migrated automatically. ([#1182](https://github.com/getsentry/sentry-godot/pull/1182))
  - `SentryOptions.enable_logs`: Logs are always enabled. They are sent when you use `SentrySDK.logger` or set `godot_logger.log_mask`. To drop logs, return `null` from `before_send_log`.
  - `SentryOptions.enable_metrics` and `SentryExperimental.enable_metrics`: Metrics are always enabled. They are sent when you use `SentrySDK.metrics`. To drop metrics, return `null` from `before_send_metric`.
  - `SentryExperimental.before_send_metric`: Use `SentryOptions.before_send_metric` instead.
  - `SentryOptions.app_hang_tracking`: Use `enable_app_hang_tracking` instead.
  - `SentryOptions.app_hang_timeout_sec`: Use `app_hang_timeout_ms` instead.
  - `SentryOptions.logger_*` options: Use the matching options in `SentryOptions.godot_logger` instead:
    - `logger_enabled` → `godot_logger.enabled`
    - `logger_include_source` → `godot_logger.include_source_context`
    - `logger_include_variables` → `godot_logger.include_variables`
    - `logger_event_mask` → `godot_logger.event_mask`
    - `logger_breadcrumb_mask` → `godot_logger.breadcrumb_mask`
    - `logger_log_mask` → `godot_logger.log_mask`
    - `logger_limits` → `godot_logger.limits`
  - `SentryOptions.logger_messages_as_breadcrumbs`: Set the `MASK_MESSAGE` flag in `godot_logger.breadcrumb_mask` instead.
  - `SentryOptions.experimental` and the `SentryExperimental` class: Removed, as they have no options left.
  - .NET: `SentryGodotOptions.EnableLogs` and `EnableMetrics`: Logs and metrics are always enabled. To drop them, return `null` from `SetBeforeSendLog` or `SetBeforeSendMetric`, respectively.
- .NET: Remove the deprecated `SentrySdk.PauseSession()`, `ResumeSession()`, `CaptureSession()`, `IsSessionActive`, and `EndSession(status)` overload. Use `StartSession()` and `EndSession()` instead ([#1184](https://github.com/getsentry/sentry-godot/pull/1184))

### Features

- Add a dialog to install, update, and remove SDK components, such as crash handlers and the crash reporter, from the editor at Project > Tools > Sentry > Manage Components ([#1143](https://github.com/getsentry/sentry-godot/pull/1143))
- Add a wizard to guide users through first-time setup of the SDK ([#1160](https://github.com/getsentry/sentry-godot/pull/1160))

### Dependencies

- Bump Native SDK from v0.17.8 to v1.0.0-beta.2
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#100-beta2)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.17.8...1.0.0-beta.2)

## 2.6.1

### Fixes

- Fix `SentryTimestamp` warning at editor startup ([#1168](https://github.com/getsentry/sentry-godot/pull/1168))
- Android: Keep sending C# events from Android 7.1 (API 25) and older after sentry.io moves its TLS certificates to Let's Encrypt in February 2027 ([announcement](https://sentry.io/changelog/were-changing-our-tls-certificate-authority-in-february-2027)). On those devices, the C# SDK's uploads to sentry.io also trust a bundled ISRG Root X1, the Let's Encrypt root they may lack. It skips this when you set `CreateHttpMessageHandler` ([#1177](https://github.com/getsentry/sentry-godot/pull/1177))

### Dependencies

- Bump Sentry Android from v8.67.0 to v8.68.0 ([#1164](https://github.com/getsentry/sentry-godot/pull/1164))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8680)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.67.0...8.68.0)
- Bump Native SDK from v0.17.7 to v0.17.8 ([#1165](https://github.com/getsentry/sentry-godot/pull/1165))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0178)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.17.7...0.17.8)
- Bump Sentry JavaScript from v11.25.0 to v11.27.0 ([#1166](https://github.com/getsentry/sentry-godot/pull/1166))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#11270)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/11.25.0...11.27.0)

## 2.6.0

### Features

- Add `auto_session_tracking` to control automatic session tracking and `session_tracking_interval_ms` to configure its background timeout ([#1069](https://github.com/getsentry/sentry-godot/pull/1069))
- Add `SentrySDK.start_session()` and `SentrySDK.end_session()` to control session boundaries manually ([#1070](https://github.com/getsentry/sentry-godot/pull/1070))
- Add an optional native crash backend for Linux and Windows, selectable through the export preset. Crashpad remains the default ([#1096](https://github.com/getsentry/sentry-godot/pull/1096))
- Add native crash backend options for crash reporting, minidump capture, thread stackwalking, and crash upload, configurable through `SentryOptions.native` and Project Settings ([#1105](https://github.com/getsentry/sentry-godot/pull/1105))
- Add `SentrySDK.get_version_info()` to inspect the loaded SDK's version, commit, backend, and variant feature tag ([#1110](https://github.com/getsentry/sentry-godot/pull/1110))
- Expose `SentryEvent.extra` via `set_extra()` and `remove_extra()` ([#1115](https://github.com/getsentry/sentry-godot/pull/1115))
- Windows/Linux: Support external crash reporter that shows a dialog after a crash, letting the player review, comment on, and send the report; configure it in Project Settings under Sentry > Crash Reporter ([#1116](https://github.com/getsentry/sentry-godot/pull/1116))
- Windows/Linux: Ship the prebuilt [Sentry Desktop Crash Reporter](https://github.com/getsentry/sentry-desktop-crash-reporter) binaries as an optional `sentry-godot-crash-reporter-<version>.zip` release asset; unpack it into your project to use it as the crash reporter ([#1118](https://github.com/getsentry/sentry-godot/pull/1118))
- Windows/Linux: Add options to customize the crash reporter dialog's appearance ([#1132](https://github.com/getsentry/sentry-godot/pull/1132))

### Improvements

- Support creating events with `SentryEvent.new()` ([#1081](https://github.com/getsentry/sentry-godot/pull/1081))
- Support creating breadcrumbs with `SentryBreadcrumb.new()`. `SentryBreadcrumb.create(message)` remains available as a convenience factory ([#1084](https://github.com/getsentry/sentry-godot/pull/1084))
- Update godot-cpp to reduce SDK package size ([#1111](https://github.com/getsentry/sentry-godot/pull/1111))
- macOS/iOS: Build Sentry Cocoa from source and link it statically into the GDExtension so exported games no longer need a separate Cocoa library ([#1138](https://github.com/getsentry/sentry-godot/pull/1138))

### Fixes

- iOS/macOS: Fix Godot errors not counting toward session errors ([#1098](https://github.com/getsentry/sentry-godot/pull/1098))
- Fix C# `SentrySdk.StartSession()` and `EndSession()` to control the sessions tracked by the SDK instead of separate .NET sessions that could double-count sessions ([#1076](https://github.com/getsentry/sentry-godot/pull/1076)).

### Deprecations

- .NET: Deprecate `PauseSession()`, `ResumeSession()`, and `CaptureSession()` as no-ops, and `IsSessionActive` as always returning `false`. The deprecated `EndSession(status)` overload ends the session but ignores the status. These compatibility APIs warn once per member at runtime and will be removed in v3 ([#1076](https://github.com/getsentry/sentry-godot/pull/1076)).
- Deprecate `SentrySDK.create_event()` in favor of `SentryEvent.new()`. The factory remains available until version 3.0 ([#1081](https://github.com/getsentry/sentry-godot/pull/1081))
- .NET: Keep `SentryGodotOptions.EnableLogs` and `EnableMetrics` as deprecated compatibility properties until v3. Both always return `true` and ignore assignments. To drop managed logs or metrics, return `null` from `SetBeforeSendLog` or `SetBeforeSendMetric`, respectively ([#1091](https://github.com/getsentry/sentry-godot/pull/1091)).

### Dependencies

- Bump Sentry .NET SDK from v6.13.0 to v7.0.1 ([#1091](https://github.com/getsentry/sentry-godot/pull/1091))
  - **Breaking:** `Scope.Release` and `Scope.Distribution` are removed. Set `Release` and `Distribution` on the options passed to `SentrySdk.Init()` instead.
  - [changelog](https://github.com/getsentry/sentry-dotnet/blob/main/CHANGELOG.md#701)
  - [diff](https://github.com/getsentry/sentry-dotnet/compare/6.13.0...7.0.1)
- Bump Sentry JavaScript from v11.12.0 to v11.25.0 ([#1097](https://github.com/getsentry/sentry-godot/pull/1097), [#1108](https://github.com/getsentry/sentry-godot/pull/1108), [#1117](https://github.com/getsentry/sentry-godot/pull/1117), [#1120](https://github.com/getsentry/sentry-godot/pull/1120), [#1122](https://github.com/getsentry/sentry-godot/pull/1122), [#1131](https://github.com/getsentry/sentry-godot/pull/1131), [#1136](https://github.com/getsentry/sentry-godot/pull/1136), [#1139](https://github.com/getsentry/sentry-godot/pull/1139), [#1141](https://github.com/getsentry/sentry-godot/pull/1141), [#1145](https://github.com/getsentry/sentry-godot/pull/1145), [#1153](https://github.com/getsentry/sentry-godot/pull/1153), [#1157](https://github.com/getsentry/sentry-godot/pull/1157), [#1159](https://github.com/getsentry/sentry-godot/pull/1159))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#11250)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/11.12.0...11.25.0)
- Bump Sentry Android from v8.64.0 to v8.67.0 ([#1109](https://github.com/getsentry/sentry-godot/pull/1109), [#1123](https://github.com/getsentry/sentry-godot/pull/1123), [#1134](https://github.com/getsentry/sentry-godot/pull/1134), [#1152](https://github.com/getsentry/sentry-godot/pull/1152))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8670)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.64.0...8.67.0)
- Bump Native SDK from v0.17.6 to v0.17.7 ([#1129](https://github.com/getsentry/sentry-godot/pull/1129))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0177)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.17.6...0.17.7)
- Bump Sentry .NET SDK from v7.0.1 to v7.1.0 ([#1133](https://github.com/getsentry/sentry-godot/pull/1133))
  - [changelog](https://github.com/getsentry/sentry-dotnet/blob/main/CHANGELOG.md#710)
  - [diff](https://github.com/getsentry/sentry-dotnet/compare/7.0.1...7.1.0)
- Bump Cocoa SDK from v9.34.0 to v9.37.0 ([#1098](https://github.com/getsentry/sentry-godot/pull/1098), [#1135](https://github.com/getsentry/sentry-godot/pull/1135), [#1154](https://github.com/getsentry/sentry-godot/pull/1154), [#1162](https://github.com/getsentry/sentry-godot/pull/1162))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9370)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.34.0...9.37.0)
- Bump Crash Reporter from v0.3.5 to v0.4.0 ([#1137](https://github.com/getsentry/sentry-godot/pull/1137), [#1151](https://github.com/getsentry/sentry-godot/pull/1151))
  - [changelog](https://github.com/getsentry/sentry-desktop-crash-reporter/blob/main/CHANGELOG.md#040)
  - [diff](https://github.com/getsentry/sentry-desktop-crash-reporter/compare/0.3.5...0.4.0)

## 2.5.1

### Fixes

- Android: Prevent main-thread hangs and potential ANRs during startup or when returning to the foreground if Android is slow to register Sentry's network or telephony listeners ([sentry-java#6537](https://github.com/getsentry/sentry-java/pull/6537))

### Dependencies

- Bump Sentry JavaScript from v11.11.0 to v11.12.0 ([#1075](https://github.com/getsentry/sentry-godot/pull/1075))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#11120)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/11.11.0...11.12.0)
- Bump Sentry .NET SDK from v6.12.1 to v6.13.0 ([#1082](https://github.com/getsentry/sentry-godot/pull/1082))
  - [changelog](https://github.com/getsentry/sentry-dotnet/blob/main/CHANGELOG.md#6130)
  - [diff](https://github.com/getsentry/sentry-dotnet/compare/6.12.1...6.13.0)
- Bump Sentry Android from v8.63.0 to v8.64.0 ([#1083](https://github.com/getsentry/sentry-godot/pull/1083))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8640)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.63.0...8.64.0)
- Bump Cocoa SDK from v9.33.0 to v9.34.0 ([#1086](https://github.com/getsentry/sentry-godot/pull/1086))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9340)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.33.0...9.34.0)

## 2.5.0

### Features

- Add opt-in automatic network metrics for peer counts, ping, packet loss, and traffic rates, configurable through `SentryOptions.auto_metrics` and Project Settings ([#1033](https://github.com/getsentry/sentry-godot/pull/1033))
- Web: Add tunneling through your own server to help avoid ad blockers ([#1057](https://github.com/getsentry/sentry-godot/pull/1057))
- Add opt-in MetricKit integration on iOS and macOS, configurable through `SentryOptions.apple.enable_metrickit` and Project Settings ([#1030](https://github.com/getsentry/sentry-godot/pull/1030))

### Fixes

- Web: Avoid unsupported syscall warnings when querying memory information ([#1058](https://github.com/getsentry/sentry-godot/pull/1058))
- Ignore focus loss for automatic metrics in headless mode ([#1049](https://github.com/getsentry/sentry-godot/pull/1049))

### Dependencies

- Bump Sentry Android from v8.61.0 to v8.63.0 ([#1044](https://github.com/getsentry/sentry-godot/pull/1044), [#1052](https://github.com/getsentry/sentry-godot/pull/1052), [#1065](https://github.com/getsentry/sentry-godot/pull/1065))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8630)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.61.0...8.63.0)
- Bump Sentry JavaScript from v11.8.0 to v11.11.0 ([#1046](https://github.com/getsentry/sentry-godot/pull/1046), [#1055](https://github.com/getsentry/sentry-godot/pull/1055), [#1066](https://github.com/getsentry/sentry-godot/pull/1066))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#11110)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/11.8.0...11.11.0)
- Bump Cocoa SDK from v9.30.2 to v9.33.0 ([#1042](https://github.com/getsentry/sentry-godot/pull/1042), [#1060](https://github.com/getsentry/sentry-godot/pull/1060))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9330)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.30.2...9.33.0)
- Bump Native SDK from v0.17.4 to v0.17.6 ([#1053](https://github.com/getsentry/sentry-godot/pull/1053), [#1064](https://github.com/getsentry/sentry-godot/pull/1064))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0176)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.17.4...0.17.6)

## 2.4.0

### Features

- Add opt-in automatic frame time and FPS metrics, configurable through `SentryOptions.auto_metrics` and Project Settings ([#1013](https://github.com/getsentry/sentry-godot/pull/1013))
- Add GPU name, CPU core count, RAM size, resolution, and current scene attributes to automatic performance metrics ([#1018](https://github.com/getsentry/sentry-godot/pull/1018))
- Add opt-in automatic rendering metrics for draw calls, primitives, and video, texture, and buffer memory usage, configurable through `SentryOptions.auto_metrics` and Project Settings ([#1021](https://github.com/getsentry/sentry-godot/pull/1021))
- Add opt-in automatic memory metrics for process resident memory, object count, and node count, configurable through `SentryOptions.auto_metrics` and Project Settings ([#1024](https://github.com/getsentry/sentry-godot/pull/1024))

### Fixes

- Android: Fix a crash when quitting the game or when the activity is destroyed ([#1034](https://github.com/getsentry/sentry-godot/pull/1034))
- Android: Flush pending data and shut down Sentry cleanly when the game exits, before Godot destroys the Android plugin ([#1037](https://github.com/getsentry/sentry-godot/pull/1037))

### Improvements

- Remove unnecessary Cocoa SDK headers and module metadata from the addon package ([#1016](https://github.com/getsentry/sentry-godot/pull/1016))

### Dependencies

- Bump Cocoa SDK from v9.29.2 to v9.30.2 ([#998](https://github.com/getsentry/sentry-godot/pull/998), [#1009](https://github.com/getsentry/sentry-godot/pull/1009), [#1022](https://github.com/getsentry/sentry-godot/pull/1022))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9302)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.29.2...9.30.2)
- Bump Sentry .NET SDK from v6.11.1 to v6.12.1 ([#999](https://github.com/getsentry/sentry-godot/pull/999), [#1020](https://github.com/getsentry/sentry-godot/pull/1020))
  - [changelog](https://github.com/getsentry/sentry-dotnet/blob/main/CHANGELOG.md#6121)
  - [diff](https://github.com/getsentry/sentry-dotnet/compare/6.11.1...6.12.1)
- Bump Sentry Android from v8.58.0 to v8.61.0 ([#1000](https://github.com/getsentry/sentry-godot/pull/1000), [#1008](https://github.com/getsentry/sentry-godot/pull/1008), [#1023](https://github.com/getsentry/sentry-godot/pull/1023))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8610)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.58.0...8.61.0)
- Bump Sentry JavaScript from v10.75.2 to v11.8.0 ([#991](https://github.com/getsentry/sentry-godot/pull/991), [#1015](https://github.com/getsentry/sentry-godot/pull/1015), [#1029](https://github.com/getsentry/sentry-godot/pull/1029))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#1180)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.75.2...11.8.0)
- Bump Native SDK from v0.17.1 to v0.17.4 ([#1006](https://github.com/getsentry/sentry-godot/pull/1006), [#1031](https://github.com/getsentry/sentry-godot/pull/1031))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0174)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.17.1...0.17.4)

## 2.3.0

### Features

- Add `SentryOptions.before_send_transaction` callback to filter or enrich span transaction events before they are sent ([#973](https://github.com/getsentry/sentry-godot/pull/973))
- .NET: Add `SentryNativeOptions.SetBeforeSendTransaction` callback to filter or enrich native transaction events from .NET ([#977](https://github.com/getsentry/sentry-godot/pull/977))
- Add `SentryHTTPRequest`, an instrumented wrapper around Godot's `HTTPRequest` that automatically creates HTTP client spans, propagates trace headers, and records HTTP breadcrumbs ([#963](https://github.com/getsentry/sentry-godot/pull/963))

### Fixes

- Apple: Keep transactions out of the GDScript `before_send` callback ([#971](https://github.com/getsentry/sentry-godot/pull/971))

### Other changes

- Demo: Refreshed the interface with responsive sections and a Sentry theme ([#988](https://github.com/getsentry/sentry-godot/pull/988))
- Demo: Add tracing examples for successful and failed span trees and instrumented HTTP requests ([#984](https://github.com/getsentry/sentry-godot/pull/984))

### Dependencies

- Bump Sentry JavaScript from v10.74.0 to v10.75.2 ([#966](https://github.com/getsentry/sentry-godot/pull/966), [#980](https://github.com/getsentry/sentry-godot/pull/980), [#982](https://github.com/getsentry/sentry-godot/pull/982))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10752)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.74.0...10.75.2)
- Bump Sentry Android from v8.56.0 to v8.58.0 ([#965](https://github.com/getsentry/sentry-godot/pull/965), [#990](https://github.com/getsentry/sentry-godot/pull/990))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8580)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.56.0...8.58.0)
- Bump Cocoa SDK from v9.28.0 to v9.29.2 ([#969](https://github.com/getsentry/sentry-godot/pull/969), [#993](https://github.com/getsentry/sentry-godot/pull/993))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9292)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.28.0...9.29.2)
- Bump Native SDK from v0.16.6 to v0.17.1 ([#975](https://github.com/getsentry/sentry-godot/pull/975), [#983](https://github.com/getsentry/sentry-godot/pull/983), [#992](https://github.com/getsentry/sentry-godot/pull/992))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0171)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.16.6...0.17.1)
- Bump Sentry .NET SDK from v6.11.0 to v6.11.1 ([#981](https://github.com/getsentry/sentry-godot/pull/981))
  - [changelog](https://github.com/getsentry/sentry-dotnet/blob/main/CHANGELOG.md#6111)
  - [diff](https://github.com/getsentry/sentry-dotnet/compare/6.11.0...6.11.1)

## 2.2.0

> [!WARNING]
> Exporting to macOS now requires macOS 12 Monterey or newer. Projects that support older macOS versions must use an earlier Sentry SDK release.

> [!IMPORTANT]
> Structured logging and metrics are now always enabled, having been on by default since `2.0.0`. The corresponding `SentryOptions.enable_logs` and `SentryOptions.enable_metrics` options and Project Settings are deprecated and no longer have any effect.
>
> We recognize that this change may inconvenience applications that relied on the opt-out. Use `SentryOptions.before_send_log` or `SentryOptions.before_send_metric` to filter logs or metrics before they are sent. This deliberate tradeoff keeps these features consistent across SDK integrations.

### Breaking changes

- Raise the minimum supported macOS version to 12.0 to match the bundled Cocoa SDK ([#899](https://github.com/getsentry/sentry-godot/pull/899))

### Features

- Add `SentrySDK.set_tags()` to efficiently update multiple tags at once ([#929](https://github.com/getsentry/sentry-godot/pull/929))
- Add current scope support to the GDScript API to enrich the telemetry captured within a specific part of the code ([#834](https://github.com/getsentry/sentry-godot/pull/834), [#835](https://github.com/getsentry/sentry-godot/pull/835), [#836](https://github.com/getsentry/sentry-godot/pull/836), [#920](https://github.com/getsentry/sentry-godot/pull/920))
  - `SentrySDK.with_scope()` runs a callable with a forked scope, `SentrySDK.get_current_scope()` returns the scope active on the calling thread, and the new `SentryScope` class carries tags, contexts, user, level, fingerprint, breadcrumbs, and attributes on top of the data set globally
  - Add `SentryScope.add_attachment()` to send a file or a block of bytes with the events captured within a scope instead of with every event ([#856](https://github.com/getsentry/sentry-godot/pull/856))
- Add the `SentryOptions.before_send_feedback` callback to filter or enrich user feedback before it is sent ([#878](https://github.com/getsentry/sentry-godot/pull/878))
  - Not supported on macOS and iOS yet, where feedback is still sent but the callback never runs
- Add Spans support to the GDScript API for measuring operations and grouping telemetry captured while they run ([#863](https://github.com/getsentry/sentry-godot/pull/863), [#875](https://github.com/getsentry/sentry-godot/pull/875), [#886](https://github.com/getsentry/sentry-godot/pull/886), [#921](https://github.com/getsentry/sentry-godot/pull/921))
  - `SentrySDK.start_span()` starts a span and makes it active, and `SentrySDK.get_active_span()` returns the active span for the calling thread
  - `SentrySDK.with_span()` runs a callable with an active span and ends it on return ([#892](https://github.com/getsentry/sentry-godot/pull/892))
  - The new `SentrySpan` class carries attributes and status; call `SentrySpan.end()` to finish the operation
  - Events captured during an active span are associated with that operation
  - `SentryOptions.traces_sample_rate` controls the share of traces sent to Sentry. It defaults to `0.0`; set it above `0.0` to enable performance tracing and send spans
  - `SentryOptions.trace_lifecycle` selects whether traces are sent as transactions or individual spans; it currently only affects Web ([#895](https://github.com/getsentry/sentry-godot/pull/895))
- Add `SentrySDK.start_new_trace()` to start a trace unconnected to the current one, so the telemetry captured afterwards is grouped separately ([#909](https://github.com/getsentry/sentry-godot/pull/909))
- Synchronize traces started in the native layer with the .NET layer, so telemetry captured from C# is associated with the same trace ([#910](https://github.com/getsentry/sentry-godot/pull/910))
- Add distributed trace propagation from spans: `SentrySpan.get_trace_headers()` returns request headers for continuing a trace, with `SentryOptions.trace_propagation_targets`, `propagate_traceparent`, and `org_id` controlling where and how they are sent ([#915](https://github.com/getsentry/sentry-godot/pull/915))

### Improvements

- Make the deprecated `SentryOptions.enable_logs` and `SentryOptions.enable_metrics` options no-ops, and remove their Project Settings counterparts ([#869](https://github.com/getsentry/sentry-godot/pull/869), [#887](https://github.com/getsentry/sentry-godot/pull/887))
- The bundled user feedback form now waits a frame for the UI to hide before capturing, so a screenshot attached to the feedback shows the game instead of the form and the text typed into it ([#880](https://github.com/getsentry/sentry-godot/pull/880))
- Report Wine and Proton metadata through the Native SDK's separate `wine` runtime context instead of the generic `runtime` context ([#890](https://github.com/getsentry/sentry-godot/pull/890), [sentry-native#1995](https://github.com/getsentry/sentry-native/pull/1995))

### Fixes

- Web: Fixed tags, breadcrumbs and other globally set data carrying over into the next session when the SDK is closed and initialized again ([#857](https://github.com/getsentry/sentry-godot/pull/857))
- Fixed attributes with an empty key not being rejected on structured logs and metrics; such attributes are now dropped and reported as an error ([#876](https://github.com/getsentry/sentry-godot/pull/876))
- .NET: Fixed the `options.Native.SetBeforeSend` callback running once for every event captured in the .NET layer, where it received a placeholder event it could neither read nor modify ([#877](https://github.com/getsentry/sentry-godot/pull/877))

### Dependencies

- Bump Cocoa SDK from v9.24.0 to v9.26.0 ([#899](https://github.com/getsentry/sentry-godot/pull/899))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9260)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.24.0...9.26.0)
- Bump Sentry Android from v8.51.0 to v8.53.0 ([#855](https://github.com/getsentry/sentry-godot/pull/855), [#866](https://github.com/getsentry/sentry-godot/pull/866))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8530)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.51.0...8.53.0)
- Bump Native SDK from v0.16.1 to v0.16.4 ([#859](https://github.com/getsentry/sentry-godot/pull/859), [#867](https://github.com/getsentry/sentry-godot/pull/867), [#888](https://github.com/getsentry/sentry-godot/pull/888))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0164)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.16.1...0.16.4)
- Bump Sentry JavaScript from v10.69.0 to v10.71.0 ([#862](https://github.com/getsentry/sentry-godot/pull/862), [#885](https://github.com/getsentry/sentry-godot/pull/885))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10710)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.69.0...10.71.0)
- Bump Sentry .NET SDK from v6.8.0 to v6.9.0 ([#874](https://github.com/getsentry/sentry-godot/pull/874))
  - [changelog](https://github.com/getsentry/sentry-dotnet/blob/main/CHANGELOG.md#690)
  - [diff](https://github.com/getsentry/sentry-dotnet/compare/6.8.0...6.9.0)

## 2.1.1

### Fixes

- Fixed missing line numbers in GDScript frames on Android with Godot 4.6 and later ([#826](https://github.com/getsentry/sentry-godot/pull/826))
- Fixed `SentrySDK.capture_event()` on Android returning a valid-looking event ID for events that were discarded, such as by `before_send` ([#845](https://github.com/getsentry/sentry-godot/pull/845))

### Dependencies

- Bump Sentry JavaScript from v10.65.0 to v10.69.0 ([#816](https://github.com/getsentry/sentry-godot/pull/816), [#819](https://github.com/getsentry/sentry-godot/pull/819), [#831](https://github.com/getsentry/sentry-godot/pull/831), [#843](https://github.com/getsentry/sentry-godot/pull/843))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10690)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.65.0...10.69.0)
- Bump Native SDK from v0.15.3 to v0.16.1 ([#818](https://github.com/getsentry/sentry-godot/pull/818), [#833](https://github.com/getsentry/sentry-godot/pull/833), [#847](https://github.com/getsentry/sentry-godot/pull/847))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0161)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.15.3...0.16.1)
- Bump Sentry Android from v8.48.0 to v8.51.0 ([#815](https://github.com/getsentry/sentry-godot/pull/815), [#822](https://github.com/getsentry/sentry-godot/pull/822), [#842](https://github.com/getsentry/sentry-godot/pull/842))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8510)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.48.0...8.51.0)
- Bump Cocoa SDK from v9.22.0 to v9.24.0 ([#821](https://github.com/getsentry/sentry-godot/pull/821), [#846](https://github.com/getsentry/sentry-godot/pull/846))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9240)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.22.0...9.24.0)
- Bump Sentry .NET SDK from v6.7.0 to v6.8.0 ([#832](https://github.com/getsentry/sentry-godot/pull/832))
  - [changelog](https://github.com/getsentry/sentry-dotnet/blob/main/CHANGELOG.md#680)
  - [diff](https://github.com/getsentry/sentry-dotnet/compare/6.7.0...6.8.0)

## 2.1.0

### Features

- Add `set_context()`, `set_user()`, and `set_fingerprint()` to the `SentryEvent` API ([#808](https://github.com/getsentry/sentry-godot/pull/808))

### Improvements

- Harden shutdown handling to avoid touching Godot state while the engine is tearing down ([#811](https://github.com/getsentry/sentry-godot/pull/811))
  - The SDK now closes as soon as the engine begins shutting down, before Godot tears down the systems it depends on
  - Fixed a crash on exit when a `SentryOptions` callback, such as `before_send`, is set to a GDScript lambda
  - The .NET layer now closes shortly before the .NET scripting runtime is torn down, letting pending .NET events flush and preventing calls into the runtime after shutdown begins
  - `init()` and `close()` now report an error when called off the main thread, matching the SDK's lifecycle requirement

### Dependencies

- Bump Cocoa SDK from v9.19.0 to v9.22.0 ([#795](https://github.com/getsentry/sentry-godot/pull/795), [#801](https://github.com/getsentry/sentry-godot/pull/801), [#806](https://github.com/getsentry/sentry-godot/pull/806), [#812](https://github.com/getsentry/sentry-godot/pull/812))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9220)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.19.0...9.22.0)
- Bump Sentry Android from v8.46.0 to v8.48.0 ([#798](https://github.com/getsentry/sentry-godot/pull/798), [#805](https://github.com/getsentry/sentry-godot/pull/805))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8480)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.46.0...8.48.0)
- Bump Sentry JavaScript from v10.62.0 to v10.65.0 ([#794](https://github.com/getsentry/sentry-godot/pull/794), [#802](https://github.com/getsentry/sentry-godot/pull/802), [#810](https://github.com/getsentry/sentry-godot/pull/810))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10650)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.62.0...10.65.0)
- Bump Native SDK from v0.15.2 to v0.15.3 ([#800](https://github.com/getsentry/sentry-godot/pull/800))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0153)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.15.2...0.15.3)
- Bump Sentry .NET SDK from v6.6.0 to v6.7.0 ([#813](https://github.com/getsentry/sentry-godot/pull/813))
  - [changelog](https://github.com/getsentry/sentry-dotnet/blob/main/CHANGELOG.md#670)
  - [diff](https://github.com/getsentry/sentry-dotnet/compare/6.6.0...6.7.0)

## 2.0.1

### Fixes

- Prevent a crash that could occur when an error is raised while another event is being processed ([#789](https://github.com/getsentry/sentry-godot/pull/789))

### Other changes

- Include the license file in the released addon and demo-project packages ([#790](https://github.com/getsentry/sentry-godot/pull/790))

### Dependencies

- Bump Sentry JavaScript from v10.61.0 to v10.62.0 ([#786](https://github.com/getsentry/sentry-godot/pull/786))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10620)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.61.0...10.62.0)

## 2.0.0

> [!TIP]
> Upgrading from `v1.x`? Check out the [Migration Guide](https://docs.sentry.io/platforms/godot/migration/).

### Breaking changes

- Add Android-specific ANR (Application Not Responding) detection options ([#749](https://github.com/getsentry/sentry-godot/pull/749))
  - ANR detection is now enabled by default; set `SentryOptions.android.enable_anr_detection` to `false` to opt out
  - ANR detection is now separate from the App Hang Tracking options (`app_hang_tracking`, `app_hang_timeout_sec`), which now apply to Apple platforms only
  - Configure these through `SentryOptions.android`, or in the **Project Settings** under **Sentry > Android > Application Not Responding**
- Align App Hang Tracking options with other gaming SDKs ([#753](https://github.com/getsentry/sentry-godot/pull/753))
  - Renamed `SentryOptions.app_hang_tracking` to `SentryOptions.enable_app_hang_tracking`; the old name remains as a deprecated alias.
  - Renamed `SentryOptions.app_hang_timeout_sec` to `SentryOptions.app_hang_timeout_ms`, now configured in milliseconds; the old name remains as a deprecated alias, and existing Project Settings are migrated automatically.
- App Hang Tracking is now enabled by default; set `SentryOptions.enable_app_hang_tracking` to `false` to opt out ([#773](https://github.com/getsentry/sentry-godot/pull/773))
- Group Godot logger options under `SentryOptions.godot_logger` ([#759](https://github.com/getsentry/sentry-godot/pull/759))
  - Moved the `SentryOptions.logger_*` options under `SentryOptions.godot_logger` (for example, `logger_event_mask` becomes `godot_logger.event_mask`); the old names remain as deprecated aliases.
  - Renamed `logger_include_source` to `godot_logger.include_source_context` as part of the move.
  - Existing Project Settings under **Sentry > Logger** are migrated automatically.
- Remove the deprecated `SentryOptions.experimental.enable_logs` and `experimental.before_send_log` properties, which had remained as compatibility forwarders since logs became generally available; use `SentryOptions.enable_logs` and `SentryOptions.before_send_log` instead ([#766](https://github.com/getsentry/sentry-godot/pull/766))

### Features

- C#/.NET support is now generally available ([#775](https://github.com/getsentry/sentry-godot/pull/775))
  - Add `options.Native.SetBeforeSend` hook to inspect, modify, or drop native events (engine, GDScript, and GDExtension errors) from the .NET layer ([#737](https://github.com/getsentry/sentry-godot/pull/737))
  - Sync trace from .NET to native layer ([#779](https://github.com/getsentry/sentry-godot/pull/779))
- Metrics are now generally available and supported on all platforms ([#755](https://github.com/getsentry/sentry-godot/pull/755))
  - Moved `enable_metrics` and `before_send_metric` from `SentryOptions.experimental` to `SentryOptions`; the experimental properties remain as deprecated aliases, and existing Project Settings are migrated automatically.
- Add `SentrySDK.bad_code` API for deliberately crashing the application to test crash reporting and native stack traces ([#765](https://github.com/getsentry/sentry-godot/pull/765))

### Improvements

- Distribute native debug symbols in a separate `sentry-godot-debug-symbols` archive instead of bundling them with the addon, reducing the size of the released addon and demo-project packages ([#747](https://github.com/getsentry/sentry-godot/pull/747))

### Fixes

- Fix editor crash on Windows when opening a project that uses C#/.NET ([#762](https://github.com/getsentry/sentry-godot/pull/762))

### Dependencies

- Bump Sentry JavaScript from v10.55.0 to v10.61.0 ([#743](https://github.com/getsentry/sentry-godot/pull/743), [#754](https://github.com/getsentry/sentry-godot/pull/754), [#764](https://github.com/getsentry/sentry-godot/pull/764), [#772](https://github.com/getsentry/sentry-godot/pull/772), [#777](https://github.com/getsentry/sentry-godot/pull/777), [#784](https://github.com/getsentry/sentry-godot/pull/784))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10610)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.55.0...10.61.0)
- Bump Cocoa SDK from v9.15.0 to v9.19.0 ([#745](https://github.com/getsentry/sentry-godot/pull/745), [#756](https://github.com/getsentry/sentry-godot/pull/756), [#768](https://github.com/getsentry/sentry-godot/pull/768), [#781](https://github.com/getsentry/sentry-godot/pull/781))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9190)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.15.0...9.19.0)
- Bump Sentry Android from v8.43.0 to v8.46.0 ([#746](https://github.com/getsentry/sentry-godot/pull/746), [#767](https://github.com/getsentry/sentry-godot/pull/767), [#771](https://github.com/getsentry/sentry-godot/pull/771), [#780](https://github.com/getsentry/sentry-godot/pull/780))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8460)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.43.0...8.46.0)
- Bump Native SDK from v0.14.2 to v0.15.2 ([#757](https://github.com/getsentry/sentry-godot/pull/757), [#769](https://github.com/getsentry/sentry-godot/pull/769), [#776](https://github.com/getsentry/sentry-godot/pull/776))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0152)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.14.2...0.15.2)

## 2.0.0-beta.2

### Features

- *Experimental*: C#/.NET support (started in `2.0.0-beta.0`)
  - Symbolicate managed stack frames on Android server-side ([#724](https://github.com/getsentry/sentry-godot/pull/724))
  - Symbolicate iOS NativeAOT stack frames server-side ([#727](https://github.com/getsentry/sentry-godot/pull/727))

### Dependencies

- Bump Sentry Android from v8.42.0 to v8.43.0 ([#731](https://github.com/getsentry/sentry-godot/pull/731))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8430)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.42.0...8.43.0)
- Bump Sentry JavaScript from v10.53.1 to v10.55.0 ([#726](https://github.com/getsentry/sentry-godot/pull/726), [#734](https://github.com/getsentry/sentry-godot/pull/734))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10550)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.53.1...10.55.0)
- Bump Sentry .NET SDK from v6.5.0 to v6.6.0 ([#730](https://github.com/getsentry/sentry-godot/pull/730))
  - [changelog](https://github.com/getsentry/sentry-dotnet/blob/main/CHANGELOG.md#660)
  - [diff](https://github.com/getsentry/sentry-dotnet/compare/6.5.0...6.6.0)
- Bump Cocoa SDK from v9.14.0 to v9.15.0 ([#729](https://github.com/getsentry/sentry-godot/pull/729))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9150)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.14.0...9.15.0)

## 2.0.0-beta.1

### Features

- *Experimental*: C#/.NET support (started in `2.0.0-beta.0`)
  - Sync trace context with .NET layer ([#696](https://github.com/getsentry/sentry-godot/pull/696))
  - Sync breadcrumbs, tags and user changes between .NET and native layers ([#701](https://github.com/getsentry/sentry-godot/pull/701), [#710](https://github.com/getsentry/sentry-godot/pull/710))
  - Fix .NET layer not closed when request comes from native layer ([#715](https://github.com/getsentry/sentry-godot/pull/715))
  - Propagate default attachments (log, screenshot, and view hierarchy) to the .NET layer so .NET events include the same attachments as native events ([#713](https://github.com/getsentry/sentry-godot/pull/713))
  - Switch to distributing .NET libs as precompiled DLLs ([#719](https://github.com/getsentry/sentry-godot/pull/719))
  - Fix occasional `EntryPointNotFoundException` during project export ([#721](https://github.com/getsentry/sentry-godot/pull/721))

### Fixes

- Honor `send_default_pii` option on Web platform ([#695](https://github.com/getsentry/sentry-godot/pull/695))

### Dependencies

- Bump Sentry Android from v8.40.0 to v8.42.0 ([#689](https://github.com/getsentry/sentry-godot/pull/689), [#720](https://github.com/getsentry/sentry-godot/pull/720))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8420)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.40.0...8.42.0)
- Bump Sentry JavaScript from v10.51.0 to v10.53.1 ([#693](https://github.com/getsentry/sentry-godot/pull/693), [#702](https://github.com/getsentry/sentry-godot/pull/702))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10531)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.51.0...10.53.1)
- Bump Cocoa SDK from v9.12.1 to v9.14.0 ([#699](https://github.com/getsentry/sentry-godot/pull/699), [#722](https://github.com/getsentry/sentry-godot/pull/722))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9140)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.12.1...9.14.0)
- Bump Native SDK from v0.14.0 to v0.14.2 ([#704](https://github.com/getsentry/sentry-godot/pull/704), [#711](https://github.com/getsentry/sentry-godot/pull/711))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0142)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.14.0...0.14.2)

## 2.0.0-beta.0

### Breaking changes

- Enable logs and disable auto-logging by default ([#680](https://github.com/getsentry/sentry-godot/pull/680))
  - `SentryOptions.enable_logs` now defaults to `true`; the Godot logger integration no longer auto-captures events as Sentry Logs. Set `SentryOptions.logger_log_mask` (e.g. `MASK_ERROR | MASK_SCRIPT | MASK_SHADER`) to opt back in.
  - Added `SentryOptions.logger_log_mask` to choose which Godot logger events are auto-captured as Sentry Logs.
  - Renamed `SentryOptions.GodotErrorMask` to `SentryOptions.GodotLoggerEventMask` and added the `MASK_MESSAGE` flag for log messages.
  - Deprecated `SentryOptions.logger_messages_as_breadcrumbs`; set the `MASK_MESSAGE` flag in `logger_breadcrumb_mask` instead.

### Features

- *Experimental*: Add C# (.NET) support ([#629](https://github.com/getsentry/sentry-godot/pull/629), [#644](https://github.com/getsentry/sentry-godot/pull/644))
  - Expose the full Sentry .NET SDK API on `Sentry.Godot.SentrySdk` ([#657](https://github.com/getsentry/sentry-godot/pull/657))
  - Add Roslyn analyzer that warns on direct `Sentry.SentrySdk` use and suggests `Sentry.Godot.SentrySdk` ([#663](https://github.com/getsentry/sentry-godot/pull/663))
  - Alias bare `SentrySdk` to `Sentry.Godot.SentrySdk` to avoid ambiguity when consumer code also does `using Sentry;` ([#664](https://github.com/getsentry/sentry-godot/pull/664))
  - Import `Sentry.Godot.props` into user's C# project automatically ([#671](https://github.com/getsentry/sentry-godot/pull/671))
  - Populate app name and version in .NET layer configuration ([#686](https://github.com/getsentry/sentry-godot/pull/686))

### Dependencies

- Bump Sentry Android from v8.39.1 to v8.40.0 ([#660](https://github.com/getsentry/sentry-godot/pull/660))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8400)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.39.1...8.40.0)
- Bump Cocoa SDK from v9.10.0 to v9.12.1 ([#661](https://github.com/getsentry/sentry-godot/pull/661), [#676](https://github.com/getsentry/sentry-godot/pull/676), [#690](https://github.com/getsentry/sentry-godot/pull/690))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9121)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.10.0...9.12.1)
- Bump Sentry JavaScript from v10.49.0 to v10.51.0 ([#665](https://github.com/getsentry/sentry-godot/pull/665), [#673](https://github.com/getsentry/sentry-godot/pull/673))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10510)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.49.0...10.51.0)
- Bump Native SDK from v0.13.7 to v0.14.0 ([#666](https://github.com/getsentry/sentry-godot/pull/666), [#679](https://github.com/getsentry/sentry-godot/pull/679))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0140)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.13.7...0.14.0)
- Bump Sentry .NET SDK from v6.2.0 to v6.5.0 ([#668](https://github.com/getsentry/sentry-godot/pull/668), [#683](https://github.com/getsentry/sentry-godot/pull/683))
  - [changelog](https://github.com/getsentry/sentry-dotnet/blob/main/CHANGELOG.md#650)
  - [diff](https://github.com/getsentry/sentry-dotnet/compare/6.2.0...6.5.0)

## 1.6.0

### Improvements

- Show export warning when iOS minimum version is too low for Sentry ([#628](https://github.com/getsentry/sentry-godot/pull/628))

### Fixes

- Fix iOS XCFramework plist reporting minimum version 12.0 instead of 15.0 ([#627](https://github.com/getsentry/sentry-godot/pull/627))
- Guard against accessing view hierarchy before scene tree is ready ([#630](https://github.com/getsentry/sentry-godot/pull/630))

### Dependencies

- Bump Cocoa SDK from v9.7.0 to v9.10.0 ([#605](https://github.com/getsentry/sentry-godot/pull/605), [#631](https://github.com/getsentry/sentry-godot/pull/631), [#635](https://github.com/getsentry/sentry-godot/pull/635))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#9100)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/9.7.0...9.10.0)
- Bump Native SDK from v0.13.2 to v0.13.7 ([#606](https://github.com/getsentry/sentry-godot/pull/606), [#621](https://github.com/getsentry/sentry-godot/pull/621), [#632](https://github.com/getsentry/sentry-godot/pull/632), [#639](https://github.com/getsentry/sentry-godot/pull/639), [#643](https://github.com/getsentry/sentry-godot/pull/643))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0137)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.13.2...0.13.7)
- Bump Sentry JavaScript from v10.44.0 to v10.49.0 ([#607](https://github.com/getsentry/sentry-godot/pull/607), [#615](https://github.com/getsentry/sentry-godot/pull/615), [#624](https://github.com/getsentry/sentry-godot/pull/624), [#638](https://github.com/getsentry/sentry-godot/pull/638), [#642](https://github.com/getsentry/sentry-godot/pull/642))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10490)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.44.0...10.49.0)
- Bump Sentry Android from v8.36.0 to v8.39.1 ([#614](https://github.com/getsentry/sentry-godot/pull/614), [#616](https://github.com/getsentry/sentry-godot/pull/616), [#636](https://github.com/getsentry/sentry-godot/pull/636), [#641](https://github.com/getsentry/sentry-godot/pull/641))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8391)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.36.0...8.39.1)

## 1.5.0

### Breaking changes

- Bumped minimum iOS version to 15.0 due to Cocoa SDK update (affects less than 1% active devices)

### Features

- Add SteamOS and Wine/Proton support ([#591](https://github.com/getsentry/sentry-godot/pull/591))
- Enable tombstone support on Android ([#584](https://github.com/getsentry/sentry-godot/pull/584))
- Add Android x86_32 builds ([#585](https://github.com/getsentry/sentry-godot/pull/585))
- Add arm64 builds for Windows & Linux ([#586](https://github.com/getsentry/sentry-godot/pull/586))
- Add scene tree support on macOS and iOS ([#589](https://github.com/getsentry/sentry-godot/pull/589))
- Support global attributes via `SentrySDK.set_attribute()` and `SentrySDK.remove_attribute()`, which are automatically included in all structured logs and metrics ([#594](https://github.com/getsentry/sentry-godot/pull/594))

### Improvements

- Add UI export hint for Android Gradle build requirement ([#582](https://github.com/getsentry/sentry-godot/pull/582))
- Set `device_type` in device context ([#587](https://github.com/getsentry/sentry-godot/pull/587))
- Enrich device context with SMBIOS hardware identity and identify Steam Deck ([#597](https://github.com/getsentry/sentry-godot/pull/597))

### Dependencies

- Bump Sentry JavaScript from v10.42.0 to v10.44.0 ([#588](https://github.com/getsentry/sentry-godot/pull/588), [#600](https://github.com/getsentry/sentry-godot/pull/600))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10440)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.42.0...10.44.0)
- Bump Cocoa SDK from v8.57.3 to v9.7.0 ([#442](https://github.com/getsentry/sentry-godot/pull/442), [#590](https://github.com/getsentry/sentry-godot/pull/590))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#970)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/8.57.3...9.7.0)
  - Lowered minimum macOS deployment target from 11.0 to 10.14 to match Cocoa SDK minimum
- Bump Sentry Android from v8.34.1 to v8.36.0 ([#592](https://github.com/getsentry/sentry-godot/pull/592), [#599](https://github.com/getsentry/sentry-godot/pull/599))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8360)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.34.1...8.36.0)

## 1.4.2

### Fixes

- Fix crash on Windows when log messages contain printf format specifiers like `%n` or `%s` without corresponding parameters; such string is now preserved as-is in the log body ([#578](https://github.com/getsentry/sentry-godot/pull/578))
- Fix options set in configuration callback not affecting event processor registration ([#580](https://github.com/getsentry/sentry-godot/pull/580))

### Dependencies

- Bump Native SDK from v0.13.1 to v0.13.2 ([#581](https://github.com/getsentry/sentry-godot/pull/581))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0132)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.13.1...0.13.2)

## 1.4.1

### Fixes

- Fix blank attachment names on Apple platforms and harden attachment handling and validation across all platforms ([#567](https://github.com/getsentry/sentry-godot/pull/567))
- Support adding attachments inside configuration callback ([#573](https://github.com/getsentry/sentry-godot/pull/573))

### Dependencies

- Bump Sentry Android from v8.34.0 to v8.34.1 ([#572](https://github.com/getsentry/sentry-godot/pull/572))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8341)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.34.0...8.34.1)

## 1.4.0

### Features

- Add Metrics support ([#553](https://github.com/getsentry/sentry-godot/pull/553))
  - Metrics are currently not supported on Apple platforms in the Godot SDK.
- Support `SENTRY_DSN`, `SENTRY_RELEASE`, and `SENTRY_ENVIRONMENT` environment variables ([#548](https://github.com/getsentry/sentry-godot/pull/548))
- Add configurable `shutdown_timeout_ms` option ([#539](https://github.com/getsentry/sentry-godot/pull/539))
- Add unit constants supported by specification that can be used with Metrics API ([#562](https://github.com/getsentry/sentry-godot/pull/562))
- Add `SentrySDK.clear_attachments()` ([#565](https://github.com/getsentry/sentry-godot/pull/565))

### Improvements

- Optimize file attachment loading in WASM bridge by reducing cross-boundary round-trips ([#538](https://github.com/getsentry/sentry-godot/pull/538))

### Fixes

- Guard export plugins with platform feature checks ([#557](https://github.com/getsentry/sentry-godot/pull/557))

### Dependencies

- Bump Sentry JavaScript from v10.39.0 to v10.42.0 ([#540](https://github.com/getsentry/sentry-godot/pull/540), [#555](https://github.com/getsentry/sentry-godot/pull/555), [#560](https://github.com/getsentry/sentry-godot/pull/560))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10420)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.39.0...10.42.0)
- Bump Native SDK from v0.12.8 to v0.13.1 ([#533](https://github.com/getsentry/sentry-godot/pull/533), [#544](https://github.com/getsentry/sentry-godot/pull/544))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0131)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.12.8...0.13.1)
- Bump Sentry Android from v8.32.0 to v8.34.0 ([#531](https://github.com/getsentry/sentry-godot/pull/531), [#561](https://github.com/getsentry/sentry-godot/pull/561))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8340)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.32.0...8.34.0)

## 1.4.0-beta.0

### Features

- Support Web platform ([#488](https://github.com/getsentry/sentry-godot/pull/488), [#532](https://github.com/getsentry/sentry-godot/pull/532))

### Dependencies

- Bump Sentry Android from v8.29.0 to v8.32.0 ([#473](https://github.com/getsentry/sentry-godot/pull/473))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8320)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.29.0...8.32.0)
- Bump Native SDK from v0.12.3 to v0.12.8 ([#487](https://github.com/getsentry/sentry-godot/pull/487))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0128)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.12.3...0.12.8)
- Bump Sentry JavaScript from v10.34.0 to v10.39.0 ([#527](https://github.com/getsentry/sentry-godot/pull/527))
  - [changelog](https://github.com/getsentry/sentry-javascript/blob/develop/CHANGELOG.md#10390)
  - [diff](https://github.com/getsentry/sentry-javascript/compare/10.34.0...10.39.0)

## 1.3.2

### Fixes

- Fix options pollution across `close()`/`init()` cycles by recreating `SentryOptions` on each initialization ([#503](https://github.com/getsentry/sentry-godot/pull/503))
- Fix warning about instantiated `SentryLogger` used as default value on startup ([#505](https://github.com/getsentry/sentry-godot/pull/505))

### Changes

- The `enable_logs` option is now turned off by default to align with other Sentry SDKs. If you want to keep it enabled, go to **Sentry > Options > Enable Logs** in the **Project Settings** and turn it on. ([#484](https://github.com/getsentry/sentry-godot/pull/484))

## 1.3.1

### Fixes

- Fix crash when sending crash reports from previous session in exported iOS projects ([#475](https://github.com/getsentry/sentry-godot/pull/475))

### Dependencies

- Bump Native SDK from v0.12.2 to v0.12.3 ([#470](https://github.com/getsentry/sentry-godot/pull/470))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0123)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.12.2...0.12.3)

## 1.3.0

### Features

- Add `environment` option to project settings ([#469](https://github.com/getsentry/sentry-godot/pull/469))

### Improvements

- Switched from shipping frameworks to dylibs on macOS to avoid Windows symlink issues and prevent TestFlight rejections caused by malformed framework bundles ([#468](https://github.com/getsentry/sentry-godot/pull/468))

### Dependencies

- Bump Sentry Android from v8.28.0 to v8.29.0 ([#465](https://github.com/getsentry/sentry-godot/pull/465))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8290)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.28.0...8.29.0)

## 1.2.0

### Features

- Structured Logs are now generally available and enabled by default ([#460](https://github.com/getsentry/sentry-godot/pull/460))
- String interpolation and custom attributes support in structured logging API ([#435](https://github.com/getsentry/sentry-godot/pull/435))

### Fixes

- Fix User Feedback UI text cursor visibility in default theme ([#445](https://github.com/getsentry/sentry-godot/pull/445))
- Fix custom tags missing in native crashes on Android ([#454](https://github.com/getsentry/sentry-godot/pull/454))

### Dependencies

- Bump Sentry Android from v8.25.0 to v8.28.0 ([#444](https://github.com/getsentry/sentry-godot/pull/444), [#452](https://github.com/getsentry/sentry-godot/pull/452), [#458](https://github.com/getsentry/sentry-godot/pull/458))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8280)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.25.0...8.28.0)
- Bump Cocoa SDK from v8.57.2 to v8.57.3 ([#448](https://github.com/getsentry/sentry-godot/pull/448))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#8573)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/8.57.2...8.57.3)
- Bump Native SDK from v0.12.1 to v0.12.2 ([#455](https://github.com/getsentry/sentry-godot/pull/455))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0122)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.12.1...0.12.2)

## 1.1.1

### Fixes

- Fixed SentryLog.set_attribute() not working on Android ([#438](https://github.com/getsentry/sentry-godot/pull/438))
- Fixed occasional crash on exit on Android ([#439](https://github.com/getsentry/sentry-godot/pull/439))
- Initialize attributes dict in CocoaSDK::log unconditionally ([#440](https://github.com/getsentry/sentry-godot/pull/440))

### Dependencies

- Bump Cocoa SDK from v8.57.0 to v8.57.2 ([#432](https://github.com/getsentry/sentry-godot/pull/432))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#8572)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/8.57.0...8.57.2)
- Bump Native SDK from v0.11.3 to v0.12.1 ([#431](https://github.com/getsentry/sentry-godot/pull/431))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0121)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.11.3...0.12.1)
- Bump Sentry Android from v8.24.0 to v8.25.0 ([#430](https://github.com/getsentry/sentry-godot/pull/430))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8250)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.24.0...8.25.0)

## 1.1.0

### Features

- Add user feedback API for collecting and sending user feedback to Sentry ([#418](https://github.com/getsentry/sentry-godot/pull/418))
- Add customizable User Feedback form that can be used for feedback submission, and as an example for custom implementations ([#422](https://github.com/getsentry/sentry-godot/pull/422))
- Access event exception values in `before_send` handler ([#415](https://github.com/getsentry/sentry-godot/pull/415))
- Add support for Structured Logging ([#409](https://github.com/getsentry/sentry-godot/pull/409))

### Improvements

- Detect when we're inside message logging to prevent SDK print operations through the Godot logger which cause runtime errors. ([#414](https://github.com/getsentry/sentry-godot/pull/414))
- Relax throttling limits on app startup ([#423](https://github.com/getsentry/sentry-godot/pull/423))
- Set app hang timeout to 5s on Apple platforms ([#416](https://github.com/getsentry/sentry-godot/pull/416))
- Add app hang tracking options and disable this feature by default ([#429](https://github.com/getsentry/sentry-godot/pull/429))

### Dependencies

- Bump Native SDK from v0.11.2 to v0.11.3 ([#420](https://github.com/getsentry/sentry-godot/pull/420))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0113)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.11.2...0.11.3)
- Bump Cocoa SDK from v8.56.2 to v8.57.0 ([#419](https://github.com/getsentry/sentry-godot/pull/419))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#8570)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/8.56.2...8.57.0)
- Bump Sentry Android from v8.23.0 to v8.24.0 ([#424](https://github.com/getsentry/sentry-godot/pull/424))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8240)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.23.0...8.24.0)

## 1.0.0

### Breaking changes

- The `attach_screenshot` and `screenshot_level` options have moved to the experimental section while we're still improving things. If you previously had it enabled, you will need to re-enable it in its new location. They're currently not recommended for production use. ([#375](https://github.com/getsentry/sentry-godot/pull/375))
- Remove `SentrySDK.get_user()` from API and ensure `user.ip_address` defaults to auto when `send_default_pii` is ON ([#392](https://github.com/getsentry/sentry-godot/pull/392))

### Improvements

- Improve scene tree data capture performance ([#373](https://github.com/getsentry/sentry-godot/pull/373))
- Set device.name to OS hostname on Windows/Linux dedicated servers ([#391](https://github.com/getsentry/sentry-godot/pull/391))
- Prevent usage of Godot logger during crash handling on Windows/Linux ([#398](https://github.com/getsentry/sentry-godot/pull/398))
- Add missing Cocoa SDK symbols to builds ([#401](https://github.com/getsentry/sentry-godot/pull/401))
- Add build option to separate debug symbols for GDExtension and crashpad_handler, and do it in the official builds ([#399](https://github.com/getsentry/sentry-godot/pull/399))
- Support separating debug symbols of Android targets ([#404](https://github.com/getsentry/sentry-godot/pull/404))
- Generate Info.plist for macOS during build ([#403](https://github.com/getsentry/sentry-godot/pull/403))

### Fixes

- Fixed setting `throttle_window_ms` to 0 should disable it ([#382](https://github.com/getsentry/sentry-godot/pull/382))
- Fixed failing to set initial user on Apple platforms ([#390](https://github.com/getsentry/sentry-godot/pull/390))
- Added missing `crashpad_wer.dll` to Windows builds and export dependencies ([#396](https://github.com/getsentry/sentry-godot/pull/396))
- Sanitize Variant values on Android, and fix custom context and local variables missing or null on Android ([#397](https://github.com/getsentry/sentry-godot/pull/397))

### Other changes

- Demo: Add "Run tests" button instead of running tests on start on mobile platforms ([#379](https://github.com/getsentry/sentry-godot/pull/379))
- Add "build_android_lib" option to SConstruct ([#384](https://github.com/getsentry/sentry-godot/pull/384))

### Dependencies

- Bump Cocoa SDK from v8.56.0 to v8.56.2 ([#383](https://github.com/getsentry/sentry-godot/pull/383), [#393](https://github.com/getsentry/sentry-godot/pull/393))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#8562)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/8.56.0...8.56.2)

- Bump Sentry Android from v8.21.1 to v8.23.0 ([#380](https://github.com/getsentry/sentry-godot/pull/380), [#402](https://github.com/getsentry/sentry-godot/pull/402))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8230)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.21.1...8.23.0)

- Bump Native SDK from v0.10.1 to v0.11.2 ([#374](https://github.com/getsentry/sentry-godot/pull/374), [#385](https://github.com/getsentry/sentry-godot/pull/385), [#405](https://github.com/getsentry/sentry-godot/pull/405))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0112)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.10.1...0.11.2)

## 1.0.0-beta.3

### Breaking changes

- Bumped the minimum Godot compatibility to `4.5-stable`, locking it in for the 1.x series. ([#369](https://github.com/getsentry/sentry-godot/pull/369))

### Improvements

- Strip invisible characters from logger breadcrumbs ([#359](https://github.com/getsentry/sentry-godot/pull/359))

### Dependencies

- Bump Cocoa SDK from v8.55.1 to v8.56.0 ([#361](https://github.com/getsentry/sentry-godot/pull/361))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#8560)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/8.55.1...8.56.0)

## 1.0.0-beta.2

### Breaking changes

- Configuration script support and `SentryConfiguration` class are removed. Instead, please use manual initialization with a configuration callback, if you need to set up SDK from code. See [#321](https://github.com/getsentry/sentry-godot/pull/321) for details.
- `enabled` option is renamed to `auto_init` for clarity, and removed from SentryOptions properties (setting it from code has no sense - we auto-initialize very early).
- `disabled_in_editor_play` option is renamed to `skip_auto_init_on_editor_play` for clarity, and removed from SentryOptions properties.
- We bumped Godot compatibility to 4.5-rc2.

### Features

- Support local variables on Android ([#334](https://github.com/getsentry/sentry-godot/pull/334))
- Allow initializing manually and shutting down SentrySDK ([#321](https://github.com/getsentry/sentry-godot/pull/321))

### Other changes

- Use threads interface for error reporting with Native SDK ([#350](https://github.com/getsentry/sentry-godot/pull/350))

### Dependencies

- Bump Sentry Android from v8.20.0 to v8.21.0 ([#352](https://github.com/getsentry/sentry-godot/pull/352))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8210)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.20.0...8.21.0)
- Bump Sentry Android from v8.21.0 to v8.21.1 ([#353](https://github.com/getsentry/sentry-godot/pull/353))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8211)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.21.0...8.21.1)
- Bump Godot compatibility to 4.5-rc2 ([#356](https://github.com/getsentry/sentry-godot/pull/356))

## 1.0.0-beta.1

### Breaking changes

First, we bumped Godot compatibility to 4.5-beta7 ([#348](https://github.com/getsentry/sentry-godot/pull/348))

Second, we've redesigned the breadcrumb API for a cleaner, more intuitive interface. Previously, `add_breadcrumb()` method accepted 5 parameters (3 of which were strings), making it confusing to use. The new approach uses a dedicated `SentryBreadcrumb` class:

```gdscript
var crumb := SentryBreadcrumb.create("Something happened")
crumb.type = "info"
crumb.set_data({"some": "data"})
SentrySDK.add_breadcrumb(crumb)
```

For simple breadcrumbs, you can use a one-liner:
```gdscript
SentrySDK.add_breadcrumb(SentryBreadcrumb.create("Something happened"))
```

This change provides better type safety, improved readability, and enables future support for the `before_breadcrumb` callback.

### Features

- Add support for script context and variables on Apple platforms ([#306](https://github.com/getsentry/sentry-godot/pull/306))
- Add SentryEvent.to_json() ([#329](https://github.com/getsentry/sentry-godot/pull/329))

### Improvements

- Improve initialization flow ([#322](https://github.com/getsentry/sentry-godot/pull/322))
- Introduce `SentryBreadcrumb` class ([#332](https://github.com/getsentry/sentry-godot/pull/332))

### Fixes

- Potential crash in SentryLogger if removed early ([#323](https://github.com/getsentry/sentry-godot/pull/323))
- Ensure compatibility with minSdk 24 on Android ([#324](https://github.com/getsentry/sentry-godot/pull/324))
- Fixed UTF-8 retention problems with native SentryEvent properties ([#345](https://github.com/getsentry/sentry-godot/pull/345))

### Other changes

- Move native and Android internal code into respective namespaces ([#333](https://github.com/getsentry/sentry-godot/pull/333))

### Dependencies

- Bump Cocoa SDK from v8.54.0 to v8.55.0 ([#318](https://github.com/getsentry/sentry-godot/pull/318))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#8550)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/8.54.0...8.55.0)
- Bump Cocoa SDK from v8.55.0 to v8.55.1 ([#349](https://github.com/getsentry/sentry-godot/pull/349))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#8551)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/8.55.0...8.55.1)
- Bump Native SDK from v0.10.0 to v0.10.1 ([#344](https://github.com/getsentry/sentry-godot/pull/344))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0101)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.10.0...0.10.1)
- Bump Sentry Android from v8.19.1 to v8.20.0 ([#325](https://github.com/getsentry/sentry-godot/pull/325))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8200)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.19.1...8.20.0)
- Bump gdUnit 4 from v5.1.0-8-g4357f3f to v5.1.0 ([#319](https://github.com/getsentry/sentry-godot/pull/319))
  - [changelog](https://github.com/MikeSchulze/gdUnit4/blob/master/CHANGELOG.md#v510)
  - [diff](https://github.com/MikeSchulze/gdUnit4/compare/v5.1.0-8-g4357f3f...v5.1.0)

## 1.0.0-beta.0

### Breaking changes

- Bump Godot compatibility to 4.5-beta5 ([#307](https://github.com/getsentry/sentry-godot/pull/307))

### Features

- Intoduce `SentryTimestamp` class to improve timestamp handling ([#286](https://github.com/getsentry/sentry-godot/pull/286))
- Support for iOS & macOS using Sentry Cocoa SDK integration ([#266](https://github.com/getsentry/sentry-godot/pull/266))
- Add option to disable logging messages as breadcrumbs ([#305](https://github.com/getsentry/sentry-godot/pull/305))

### Improvements

- Make error throttling smarter by factoring in error message ([#287](https://github.com/getsentry/sentry-godot/pull/287))

### Other changes

- Add iOS framework as optional build target ([#290](https://github.com/getsentry/sentry-godot/pull/290))
- Add demo icon ([#302](https://github.com/getsentry/sentry-godot/pull/302))

### Dependencies

- Bump Cocoa SDK from v8.53.2 to v8.54.0 ([#304](https://github.com/getsentry/sentry-godot/pull/304))
  - [changelog](https://github.com/getsentry/sentry-cocoa/blob/main/CHANGELOG.md#8540)
  - [diff](https://github.com/getsentry/sentry-cocoa/compare/8.53.2...8.54.0)
- Bump Native SDK from v0.9.1 to v0.10.0 ([#311](https://github.com/getsentry/sentry-godot/pull/311))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0100)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.9.1...0.10.0)
- Bump Sentry Android from v8.18.0 to v8.19.1 ([#312](https://github.com/getsentry/sentry-godot/pull/312), [#315](https://github.com/getsentry/sentry-godot/pull/315))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8191)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.18.0...8.19.1)

## 1.0.0-alpha.3

### Breaking changes

- Remove `disabled_in_editor` option in favor of disabling SDK in the Godot editor by default.([#277](https://github.com/getsentry/sentry-godot/pull/277))
- Bump Godot minimum version to `4.5-beta4` ([#285](https://github.com/getsentry/sentry-godot/pull/285))

### Fixes

- Prevent feedback loops in SentryLogger ([#275](https://github.com/getsentry/sentry-godot/pull/275))
- Fix `release` option not honored if set to a custom value in the project settings, and fix parsing of `app_name`/`app_version` replacement tokens if set via a configuration script. ([#276](https://github.com/getsentry/sentry-godot/pull/276))
- Remove `libatomic.so.1` dependency on Linux ([#278](https://github.com/getsentry/sentry-godot/pull/278))
- Prevent stack overflow in variant conversion ([#284](https://github.com/getsentry/sentry-godot/pull/284))

### Dependencies

- Bump Sentry Android from v8.17.0 to v8.18.0 ([#282](https://github.com/getsentry/sentry-godot/pull/282))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8180)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.17.0...8.18.0)

## 1.0.0-alpha.2

### Features

- Auto-enable required project settings ([#260](https://github.com/getsentry/sentry-godot/pull/260))
- Add `disabled_in_editor_play` option ([#262](https://github.com/getsentry/sentry-godot/pull/262))

### Fixes

- Allow configuration script to run even if SDK is initially disabled in project settings ([#258](https://github.com/getsentry/sentry-godot/pull/258))
- Fix runtime errors with logger connecting to signal and early initialization ([#265](https://github.com/getsentry/sentry-godot/pull/265))
- Fix context-related errors generated at runtime with early intialization ([#264](https://github.com/getsentry/sentry-godot/pull/264))

## 1.0.0-alpha.1

### Fixes

- Check options.enabled during SDK initialization ([#250](https://github.com/getsentry/sentry-godot/pull/250))
- Fix crashing when SDK is disabled via options ([#253](https://github.com/getsentry/sentry-godot/pull/253))

## 1.0.0-alpha.0

### Breaking changes

- Minimum Godot version required is now 4.5, which is needed for the Logger interface ([#201](https://github.com/getsentry/sentry-godot/pull/201)) and Android support ([#169](https://github.com/getsentry/sentry-godot/pull/169))

### Features

- Initial Android support ([#169](https://github.com/getsentry/sentry-godot/pull/169))
- Refine demo for mobile screens ([#196](https://github.com/getsentry/sentry-godot/pull/196))
- Add user attachments support ([#205](https://github.com/getsentry/sentry-godot/pull/205))
- Provide x86_32 builds for Windows and Linux ([#218](https://github.com/getsentry/sentry-godot/pull/218))
- Support for the new Logger interface (more accurate error reporting), script stack traces and local variables in Godot 4.5 ([#201](https://github.com/getsentry/sentry-godot/pull/201))
- Provide noop (stub) builds for unsupported platforms ([#239](https://github.com/getsentry/sentry-godot/pull/239))

### Fixes

- Fixed Godot 4.5 complaining that "usage" is not supported ([#214](https://github.com/getsentry/sentry-godot/pull/214))

### Other changes

- Filter SDK messages in logger ([#233](https://github.com/getsentry/sentry-godot/pull/233))

### Dependencies

- Bump Native SDK from v0.9.0 to v0.9.1 ([#210](https://github.com/getsentry/sentry-godot/pull/210))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#091)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.9.0...0.9.1)
- Bump Sentry Android from v8.14.0 to v8.17.0 ([#212](https://github.com/getsentry/sentry-godot/pull/212), [#242](https://github.com/getsentry/sentry-godot/pull/242))
  - [changelog](https://github.com/getsentry/sentry-java/blob/main/CHANGELOG.md#8170)
  - [diff](https://github.com/getsentry/sentry-java/compare/8.14.0...8.17.0)
- Bump gdUnit 4 from v5.0.4 to v5.0.5 ([#221](https://github.com/getsentry/sentry-godot/pull/221))
  - [changelog](https://github.com/MikeSchulze/gdUnit4/blob/master/CHANGELOG.md#v505)
  - [diff](https://github.com/MikeSchulze/gdUnit4/compare/v5.0.4...v5.0.5)
- Bump godot-cpp to sync with Godot 4.5-beta3 ([#246](https://github.com/getsentry/sentry-godot/pull/246))

## 0.6.1

### Fixes

- Ensure crashpad_handler has executable permissions on Unix exports ([#207](https://github.com/getsentry/sentry-godot/pull/207))

### Dependencies

- Bump gdUnit 4 from v5.0.0 to v5.0.4 ([#193](https://github.com/getsentry/sentry-godot/pull/193), [#197](https://github.com/getsentry/sentry-godot/pull/197))
  - [changelog](https://github.com/MikeSchulze/gdUnit4/blob/master/CHANGELOG.md#v504)
  - [diff](https://github.com/MikeSchulze/gdUnit4/compare/v5.0.0...v5.0.4)

## 0.6.0

### Breaking changes

- Remove `on_crash` hook in favor of `SentryEvent.is_crash()`: `before_send` is now called for crash events too, and you can check if it's a crash event by calling `event.is_crash()` ([#181](https://github.com/getsentry/sentry-godot/pull/181))

### Fixes

- Filter out warnings about missing attachment files that may not exist in some scenarios (screenshot.jpg and view-hierarchy.json) ([#189](https://github.com/getsentry/sentry-godot/pull/189))
- Fix crash in code editor when `disabled_in_editor` is ON ([#191](https://github.com/getsentry/sentry-godot/pull/191))

### Other changes

- Rename "addons/sentrysdk" to "addons/sentry" ([#180](https://github.com/getsentry/sentry-godot/pull/180))
- Improve thread safety ([#186](https://github.com/getsentry/sentry-godot/pull/186))

### Dependencies

- Bump Native SDK from v0.8.4 to v0.9.0 ([#175](https://github.com/getsentry/sentry-godot/pull/175), [#190](https://github.com/getsentry/sentry-godot/pull/190))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#090)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.8.4...0.9.0)
- Bump gdUnit 4 from v4.5.0 to v5.0.0 ([#185](https://github.com/getsentry/sentry-godot/pull/185))
  - [changelog](https://github.com/MikeSchulze/gdUnit4/blob/master/CHANGELOG.md#v500)
  - [diff](https://github.com/MikeSchulze/gdUnit4/compare/v4.5.0...v5.0.0)

## 0.5.0

### Breaking changes

- Remove `logger` argument from `SentrySDK.capture_message(...)`. This shouldn't be disruptive as the logger argument is seldom used and it had a default value. ([#162](https://github.com/getsentry/sentry-godot/pull/162))

### Features

- Capture scene tree hierarchy data by enabling `attach_scene_tree` option ([#143](https://github.com/getsentry/sentry-godot/pull/143))

### Dependencies

- Bump Native SDK from v0.8.3 to v0.8.4 ([#161](https://github.com/getsentry/sentry-godot/pull/161))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#084)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.8.3...0.8.4)

## 0.4.2

### Various fixes & improvements

- Fix release branch ref in CI (#158) by @limbonaut

## 0.4.1

### Other improvements

- Distribute signed macOS binaries ([#156](https://github.com/getsentry/sentry-godot/pull/156))

## 0.4.0

### Breaking changes

- Renamed `debug_verbosity` => `diagnostic_level` to better align with established Sentry features ([#154](https://github.com/getsentry/sentry-godot/pull/154))
- Mark options as basic and advanced to have a cleaner interface, and move error logger tunables into their own sub-page. This is a BREAKING change so make sure to reapply those error logger values if you're changing the defaults. ([#155](https://github.com/getsentry/sentry-godot/pull/155))

### Features

- Introduce `screenshot_level` option and `before_capture_screenshot` hook to provide fine-grained control over when screenshots are taken. ([#153](https://github.com/getsentry/sentry-godot/pull/153))

## 0.3.1

### Fixes

- Optimize screenshot feature to reduce stutters ([#148](https://github.com/getsentry/sentry-godot/pull/148))
- Don't process screenshot when `attach_screenshot` option is disabled ([#145](https://github.com/getsentry/sentry-godot/pull/145))
- Add missing documentation for `debug_verbosity` option ([#147](https://github.com/getsentry/sentry-godot/pull/147))

### Dependencies

- Bump Native SDK from v0.8.1 to v0.8.3 ([#144](https://github.com/getsentry/sentry-godot/pull/144), [#152](https://github.com/getsentry/sentry-godot/pull/152))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#083)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.8.1...0.8.3)

## 0.3.0

### Features

- Show debug messages in Godot Output panel ([#135](https://github.com/getsentry/sentry-godot/pull/135))

### Fixes

- Fixed error logger not working properly on macOS and not showing debug output in the Output panel ([#138](https://github.com/getsentry/sentry-godot/pull/138))
- Fixed demo project failing to initialize in exported environment ([#141](https://github.com/getsentry/sentry-godot/pull/141))
- Fixed demo output not updating in exported project ([#142](https://github.com/getsentry/sentry-godot/pull/142))

## 0.2.0

### Breaking changes

- Renamed the **Sentry/Config** category in Project Settings to **Sentry/Options** ([#119](https://github.com/getsentry/sentry-godot/pull/119)). This change invalidates all previously set options in project settings. To migrate, open your `project.godot` file in a text editor and replace all instances of "sentry/config" with "sentry/options".

### Features

- In-editor class reference documentation ([#104](https://github.com/getsentry/sentry-godot/pull/104))
- Capture screenshots when enabled via `attach_screenshot` option ([#128](https://github.com/getsentry/sentry-godot/pull/128))

### Fixes

- Fix `user.id` not assigned to `installation_id` by default ([#118](https://github.com/getsentry/sentry-godot/pull/118))
- Don't try to fix crashpad_handler Unix permissions on Windows ([#132](https://github.com/getsentry/sentry-godot/pull/132))

### Dependencies

- Bump Native SDK from v0.7.20 to v0.8.1 ([#126](https://github.com/getsentry/sentry-godot/pull/126), [#133](https://github.com/getsentry/sentry-godot/pull/133))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#081)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.7.20...0.8.1)

## 0.1.2

### Breaking changes

- The SDK no longer automatically persists user data on disk. If you want to persist user data, make sure to save it manually.
- `SentryUser.is_user_valid()` was replaces in favor of `SentryUser.is_empty()`.

### Features

- Add auto debug mode ([#73](https://github.com/getsentry/sentry-godot/pull/73))
- New method `SentrySDK.is_enabled()` ([#82](https://github.com/getsentry/sentry-godot/pull/82))
- Explicitly set `user.ip_address` to "{{auto}}" if `options.send_default_pii` is enabled and the user data is not set in a configuration script ([#101](https://github.com/getsentry/sentry-godot/pull/101))

### Fixes

- Fix issues with exporting crashpad_handler dependency and resolving path to crashpad_handler on macOS in exported projects ([#108](https://github.com/getsentry/sentry-godot/pull/108))

### Dependencies

- Bump Native SDK from v0.7.19 to v0.7.20 ([#84](https://github.com/getsentry/sentry-godot/pull/84))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0720)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.7.19...0.7.20)

## 0.1.1

### Fixes

- Fix crashes on macOS with GodotSteam in the same project ([#92](https://github.com/getsentry/sentry-godot/pull/92))
- Autofix crashpad handler executable bit permissions on macOS and Linux ([#96](https://github.com/getsentry/sentry-godot/pull/96))
- Fix build warnings on macOS, use newer Xcode & synchronize macOS deployment target for better compatibility with older OS versions ([#93](https://github.com/getsentry/sentry-godot/pull/93))

## 0.1.0

### Features

- Improve & expose `SentryOptions` class ([#56](https://github.com/getsentry/sentry-godot/pull/56))
- Create or modify events using `SentryEvent` objects and new SDK methods: `SentrySDK.create_event()`, `SentrySDK.capture_event(event)` ([#51](https://github.com/getsentry/sentry-godot/pull/51))
- New `environment` property in `SentryOptions` and better auto-naming to prioritize development environments ([#66](https://github.com/getsentry/sentry-godot/pull/66))
- Configure the SDK via GDScript and filter events using event hooks `before_send` and `on_crash`. The new `SentryConfiguration` class can be extended in a script and assigned in options to configure the SDK during initialization. However, due to the way scripting is initialized in the Godot Engine, this comes with a trade-off: a slightly later initialization. If a configuration script is assigned, initialization must be delayed until ScriptServer is ready to load and run the user script. ([#60](https://github.com/getsentry/sentry-godot/pull/60))
- New `dist` property in `SentryOptions` ([#74](https://github.com/getsentry/sentry-godot/pull/74))
- Click to copy UUIDs in the demo project ([#78](https://github.com/getsentry/sentry-godot/pull/78))
- Customize `SentryEvent` tags ([#72](https://github.com/getsentry/sentry-godot/pull/72))

### Improvements

- Refine sentry-native build step and improve tracking of build artifacts ([#71](https://github.com/getsentry/sentry-godot/pull/71))

### Dependencies

- Bump Native SDK from v0.7.17 to v0.7.19 ([#61](https://github.com/getsentry/sentry-godot/pull/61), [#63](https://github.com/getsentry/sentry-godot/pull/63))
  - [changelog](https://github.com/getsentry/sentry-native/blob/master/CHANGELOG.md#0719)
  - [diff](https://github.com/getsentry/sentry-native/compare/0.7.17...0.7.19)

## 0.0.3

### Various fixes & improvements

- add release registry (cae6ce4c) by @bruno-garcia

## 0.0.2

### Dependencies

- Bump sentry-native to 0.7.17 ([#53](https://github.com/getsentry/sentry-godot/pull/53))

## 0.0.1

Initial release
