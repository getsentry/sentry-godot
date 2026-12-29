using System;
using Sentry.Godot.Interop;
using Sentry.Godot.Internal;
using System.Collections.Generic;

namespace Sentry.Godot;

/// <summary>
/// Configures the Sentry SDK for Godot.
/// </summary>
/// <remarks>
/// <see cref="SentryOptions.AutoSessionTrackingInterval"/> applies to Android, iOS, and macOS only.
/// Regular expressions in <see cref="SentryOptions.TracePropagationTargets"/> sync to the native layer using only
/// their pattern. Constructor-supplied <see cref="System.Text.RegularExpressions.RegexOptions"/> are not preserved.
/// For case-insensitive matching in both layers, include <c>(?i)</c> in the pattern instead of using
/// <see cref="System.Text.RegularExpressions.RegexOptions.IgnoreCase"/>.
/// </remarks>
public sealed class SentryGodotOptions : SentryOptions
{
    public SentryGodotOptions()
    {
        IsGlobalModeEnabled = true;
        EnableScopeSync = true;
        ScopeObserver = new GodotScopeObserver();

        AddInAppExclude("Godot");
        AddIntegration(new GodotSdkIntegration());

        AddEventProcessor(new DefaultAttachmentsProcessor());
    }

    /// <summary>
    /// Configuration that applies to the native layer, including the before-send hook
    /// for native events such as engine, GDExtension and GDScript errors.
    /// </summary>
    public SentryNativeOptions Native { get; } = new();

    /// <summary>
    /// If enabled, the SDK will attach the Godot log file to the event.
    /// </summary>
    public bool AttachLog { get; set; } = true;

    /// <summary>
    /// If enabled, the SDK captures scene tree hierarchy data with each event.
    /// </summary>
    public bool AttachSceneTree { get; set; } = false;

    /// <summary>
    /// If enabled, the SDK captures screenshots for events meeting or exceeding <see cref="ScreenshotLevel"/>.
    /// </summary>
    /// <remarks>
    /// This feature is experimental and may impact performance. Test before enabling in production.
    /// </remarks>
    public bool AttachScreenshot { get; set; } = false;

    /// <summary>
    /// Minimum event level for which screenshots are captured.
    /// </summary>
    public SentryLevel ScreenshotLevel { get; set; } = SentryLevel.Fatal;

    /// <summary>
    /// If enabled, the SDK monitors the main thread and reports hang events
    /// when it becomes unresponsive for longer than <see cref="AppHangTimeout"/>.
    /// </summary>
    /// <remarks>
    /// This feature applies to iOS and macOS only. On Android, <see cref="Android"/> configures
    /// ANR (Application Not Responding) detection instead.
    /// The Cocoa SDK deprecated this app hang tracker because it can report false positives, and will remove it in
    /// its next major version. Use <see cref="SentryAppleOptions.EnableMetricKit"/> for hang diagnostics provided by
    /// the operating system instead.
    /// </remarks>
    public bool EnableAppHangTracking { get; set; } = true;

    /// <summary>
    /// Duration after which the application is considered to have hanged.
    /// </summary>
    public TimeSpan AppHangTimeout { get; set; } = TimeSpan.FromSeconds(5.0);

    /// <summary>
    /// Configures the capture of Godot errors and log messages as Sentry events, breadcrumbs,
    /// and logs. See <see cref="SentryGodotLoggerOptions"/>.
    /// </summary>
    public SentryGodotLoggerOptions GodotLogger { get; set; } = new SentryGodotLoggerOptions();

    /// <summary>
    /// Configures Android-specific options, such as ANR (Application Not Responding) detection.
    /// </summary>
    public SentryAndroidOptions Android { get; set; } = new SentryAndroidOptions();

    /// <summary>
    /// Configures options specific to Apple platforms (iOS and macOS), such as the MetricKit integration.
    /// </summary>
    public SentryAppleOptions Apple { get; set; } = new SentryAppleOptions();

    /// <summary>
    /// Configures the crash reporter, which shows a dialog after a crash on Linux and Windows.
    /// See <see cref="SentryCrashReporterOptions"/>.
    /// </summary>
    public SentryCrashReporterOptions CrashReporter { get; set; } = new SentryCrashReporterOptions();

    /// <summary>
    /// Configures automatic collection of frame, rendering, memory, and network metrics.
    /// </summary>
    public SentryAutoMetricsOptions AutoMetrics { get; set; } = new SentryAutoMetricsOptions();

    /// <summary>
    /// Configures experimental features. Use this to enable and configure features that are not yet stable or
    /// generally available in this SDK.
    /// </summary>
    public SentryExperimentalOptions Experimental { get; } = new();

    private readonly List<SentryAttachment> _defaultAttachments = [];

    internal IReadOnlyList<SentryAttachment> DefaultAttachments => _defaultAttachments;

    internal void AddDefaultAttachment(SentryAttachment attachment)
    {
        if (attachment is null)
        {
            return;
        }
        _defaultAttachments.Add(attachment);
    }

    /// <summary>
    /// Reads resolved options from the native SentryOptions.
    /// </summary>
    /// <remarks>
    /// Since the native SDK initializes before .NET, treat native options as single
    /// source of truth for those options that are common to both.
    /// </remarks>
    internal void ApplyNativeOptions()
    {
        NativeBridge.ApplyNativeOptions(this);
    }

    /// <summary>
    /// Applies default option values from the native layer, which may be overridden by the user callback.
    /// </summary>
    internal void ApplyNativeOptionsDefaults()
    {
        NativeBridge.ApplyNativeOptionsDefaults(this);
    }

    /// <summary>
    /// Applies template substitutions to options that may have been set by user callback.
    /// </summary>
    internal void ApplyTemplateSubstitutions()
    {
        if (Release != null)
        {
            Release = Release.Replace("{app_name}", NativeBridge.GetAppName())
                              .Replace("{app_version}", NativeBridge.GetAppVersion());
        }

        if (Environment == "{auto}")
        {
            var detectedEnv = NativeBridge.DetectEnvironment();
            if (detectedEnv != null)
            {
                Environment = detectedEnv;
            }
            else
            {
                GodotLog.Error("Failed to detect environment automatically.");
            }
        }
    }
}

/// <summary>
/// Contains configuration options for automatic performance metrics. Access this configuration through
/// <see cref="SentryGodotOptions.AutoMetrics"/> or Project Settings under Sentry &gt; Auto Metrics.
/// </summary>
/// <remarks>
/// Automatic collection is disabled by default and does not affect metrics sent manually.
/// Attributes include <c>gpu.name</c>, <c>cpu.cores</c>, <c>ram.gb</c>, <c>res.x</c>, <c>res.y</c>,
/// and <c>scene</c> when available. Resolution describes the root viewport's target size in pixels,
/// before window stretching and after 3D scaling.
/// Collection pauses while the application is unfocused or paused by the operating system.
/// <c>SceneTree.Paused</c> and <c>Engine.TimeScale</c> do not affect collection.
/// To learn more, visit <see href="https://docs.sentry.io/platforms/godot/metrics/">Metrics documentation</see>.
/// </remarks>
/// <seealso cref="SentryGodotOptions"/>
public sealed class SentryAutoMetricsOptions
{
    /// <summary>
    /// If enabled, the SDK sends <c>game.perf.frame_time</c> as a distribution in milliseconds
    /// and <c>game.perf.fps</c> as a gauge.
    /// </summary>
    /// <remarks>
    /// Frame time measures elapsed time between process callbacks, including VSync and frame limiting.
    /// The collector randomly samples one frame per <see cref="FrameMetricsIntervalSec"/> interval.
    /// As more clients send frame samples, aggregate percentiles become more reliable,
    /// though sampling can miss rare hitches.
    /// </remarks>
    public bool EnableFrameMetrics { get; set; }

    /// <summary>
    /// If enabled, the SDK sends gauges for draw calls, rendered primitives, and video memory usage
    /// from Godot's <c>Performance</c> monitors.
    /// </summary>
    /// <remarks>
    /// <c>game.perf.render.draw_calls</c> counts draw calls in the last rendered frame.
    /// <c>game.perf.render.primitives</c> counts vertices or indices rendered in the last frame,
    /// including depth and shadow passes.
    /// <c>game.perf.render.video_mem_used</c> reports total video memory used, including texture,
    /// buffer, and other allocations, in bytes.
    /// <c>game.perf.render.texture_mem_used</c> reports texture memory used, in bytes.
    /// <c>game.perf.render.buffer_mem_used</c> reports render buffer memory used, in bytes.
    /// </remarks>
    public bool EnableRenderingMetrics { get; set; }

    /// <summary>
    /// If enabled, the SDK sends <c>game.perf.used_memory</c> for RAM used by the game process, in bytes,
    /// <c>game.perf.object_count</c> for instantiated objects, including nodes, and
    /// <c>game.perf.node_count</c> for nodes in the scene tree, including its root.
    /// </summary>
    /// <remarks>
    /// RAM usage is collected on Windows, Linux, Android, macOS, and iOS. Skipped on other platforms.
    /// </remarks>
    public bool EnableMemoryMetrics { get; set; }

    /// <summary>
    /// If enabled, the SDK sends network gauges using the default <c>SceneTree</c> multiplayer API.
    /// </summary>
    /// <remarks>
    /// <c>game.perf.net.num_peers</c> counts connected remote peers, excluding this instance.
    /// Servers and mesh peers only.
    /// <c>game.perf.net.ping</c> measures the client's round-trip time to the server, in milliseconds.
    /// <c>game.perf.net.ping_peer_avg</c> and <c>game.perf.net.ping_peer_max</c> measure average and
    /// highest peer round-trip times, in milliseconds. Servers and mesh peers only.
    /// <c>game.perf.net.packet_loss_ratio</c> measures the client's smoothed outgoing packet-loss
    /// estimate toward the server, based on reliable-transmission timeouts. Reads
    /// <c>ENetPacketPeer.PEER_PACKET_LOSS</c> and converts it to a ratio.
    /// <c>game.perf.net.in_rate</c> and <c>game.perf.net.out_rate</c> measure bytes received and sent
    /// per second, including ENet protocol traffic and retransmissions.
    /// <c>game.perf.net.in_packets</c> and <c>game.perf.net.out_packets</c> measure UDP datagrams
    /// received and sent per second, rather than RPC or game-message counts.
    /// Peer counts are supported with all transports. Ping, packet loss, and traffic rates
    /// are supported only with ENet.
    /// Ping includes Godot's network-processing delays. It describes the latency the game
    /// experiences, but cannot isolate network delay from processing delay.
    /// Traffic collection resets ENet's shared byte and packet counters. Other code reading
    /// those counters affects these measurements, and vice versa.
    /// </remarks>
    public bool EnableNetworkMetrics { get; set; }

    /// <summary>
    /// Interval between frame metric collections, in seconds.
    /// Used only when <see cref="EnableFrameMetrics"/> is enabled.
    /// </summary>
    public double FrameMetricsIntervalSec { get; set; } = 1.0;

    /// <summary>
    /// Interval between rendering metric collections, in seconds.
    /// Used only when <see cref="EnableRenderingMetrics"/> is enabled.
    /// </summary>
    public double RenderingMetricsIntervalSec { get; set; } = 1.0;

    /// <summary>
    /// Interval between memory metric collections, in seconds.
    /// Used only when <see cref="EnableMemoryMetrics"/> is enabled.
    /// </summary>
    public double MemoryMetricsIntervalSec { get; set; } = 60.0;

    /// <summary>
    /// Interval between network metric collections, in seconds.
    /// Used only when <see cref="EnableNetworkMetrics"/> is enabled.
    /// </summary>
    public double NetworkMetricsIntervalSec { get; set; } = 10.0;
}

/// <summary>
/// Contains configuration options for experimental features of the Sentry SDK. These features may be unstable or
/// subject to change in future versions. Access these options through <see cref="SentryGodotOptions.Experimental"/>
/// or Project Settings under Sentry &gt; Experimental.
/// </summary>
/// <seealso cref="SentryGodotOptions"/>
public sealed class SentryExperimentalOptions
{
    /// <summary>
    /// Configures Session Replay, which records what the player sees. See <see cref="SentryReplayOptions"/>.
    /// </summary>
    public SentryReplayOptions SessionReplay { get; } = new();
}

/// <summary>
/// Contains configuration options for Session Replay, which captures gameplay footage and sends it to Sentry.
/// Access these options through <see cref="SentryExperimentalOptions.SessionReplay"/> or Project Settings
/// under Sentry &gt; Experimental.
/// </summary>
/// <remarks>
/// Session Replay is off by default. Set either or both sample rates above 0.0 to enable it.
/// <see cref="SessionSampleRate"/> controls the fraction of sessions recorded and sent from the start.
/// In the remaining sessions, <see cref="OnErrorSampleRate"/> controls the chance of sending a replay when an error occurs.
/// To learn more, visit <see href="https://docs.sentry.io/product/explore/session-replay/">Session Replay documentation</see>.
/// Session Replay is available on Android 8.0 or later. These options have no effect on other platforms yet.
/// Replays include everything shown on the game's screen, without masking. Consider what personal information
/// your game displays before turning this feature on.
/// </remarks>
/// <seealso cref="SentryExperimentalOptions"/>
public sealed class SentryReplayOptions
{
    /// <summary>
    /// Probability that the SDK records and sends a session from the start, ranging from 0.0 to 1.0.
    /// For example, <c>0.1</c> gives each session a 10% chance of being recorded from the start.
    /// </summary>
    public double SessionSampleRate { get; set; } = 0.0;

    /// <summary>
    /// Probability that an error triggers a replay, ranging from 0.0 to 1.0.
    /// Applies only to sessions not selected by <see cref="SessionSampleRate"/>.
    /// </summary>
    /// <remarks>
    /// When this value is above 0.0, the SDK starts recording at the beginning of each session and keeps up to
    /// 30 seconds of the most recent gameplay in a rolling buffer. Each time an error occurs while buffering,
    /// the SDK uses this probability to decide whether to send the buffered footage to Sentry. Once it sends
    /// the footage, the SDK continues recording and sending gameplay for the rest of the session.
    /// </remarks>
    public double OnErrorSampleRate { get; set; } = 0.0;

    /// <summary>
    /// Video quality of replays. Higher quality produces larger uploads and requires more processing power to encode.
    /// </summary>
    public SentryReplayQuality Quality { get; set; } = SentryReplayQuality.Medium;
}

/// <summary>
/// Video quality of session replays.
/// </summary>
public enum SentryReplayQuality
{
    /// <summary>Lowest video quality, with the smallest uploads.</summary>
    Low = 0,
    /// <summary>Balance between video quality and upload size.</summary>
    Medium = 1,
    /// <summary>Highest video quality, with the largest uploads.</summary>
    High = 2,
}

/// <summary>
/// Bitfield mask for Godot logger events.
/// </summary>
/// <remarks>
/// Used to specify which Godot logger events are captured as Sentry events, breadcrumbs and logs.
/// </remarks>
[Flags]
public enum GodotLoggerEventMask
{
    /// <summary>No logger errors or messages will be captured.</summary>
    None = 0,
    /// <summary>Native (C++) and engine errors, which may also originate from a script.</summary>
    Error = 1 << 0,
    /// <summary>Warnings.</summary>
    Warning = 1 << 1,
    /// <summary>Script errors.</summary>
    Script = 1 << 2,
    /// <summary>Shader errors.</summary>
    Shader = 1 << 3,
    // NOTE: Bits 4-6 are reserved for any additional Godot error types that may be added in the future.
    /// <summary>Log messages such as <c>GD.Print()</c> statements.</summary>
    Message = 1 << 7
}

/// <summary>
/// Contains configuration options that control how the SDK captures Godot errors and log messages
/// as Sentry events, breadcrumbs, and logs. Access this configuration through
/// <see cref="SentryGodotOptions.GodotLogger"/>.
/// </summary>
/// <remarks>
/// This includes engine errors, GDScript and shader errors, GDExtension errors, <c>GD.PushError()</c>
/// and <c>GD.PushWarning()</c> statements, as well as log messages from <c>GD.Print()</c> and
/// similar functions.
/// These options control Godot-side error reporting, not .NET errors.
/// </remarks>
/// <seealso cref="SentryGodotOptions"/>
public sealed class SentryGodotLoggerOptions
{
    /// <summary>
    /// If enabled, the SDK will capture logged errors as events, breadcrumbs and/or logs, as defined
    /// by <see cref="EventMask"/>, <see cref="BreadcrumbMask"/> and <see cref="LogMask"/>.
    /// Crashes are always captured.
    /// </summary>
    /// <remarks>
    /// This setting controls GDScript/engine error reporting, not .NET errors.
    /// </remarks>
    public bool Enabled { get; set; } = true;

    /// <summary>
    /// If enabled, the SDK will include the surrounding source code of logged errors, if available
    /// in the exported project.
    /// </summary>
    /// <remarks>
    /// This setting controls GDScript error reporting, not .NET errors.
    /// </remarks>
    public bool IncludeSourceContext { get; set; } = true;

    /// <summary>
    /// If enabled, the SDK will include local variables from stack traces when capturing script errors.
    /// This allows showing the values of variables at each frame in the call stack. Requires enabling
    /// the <c>debug/settings/gdscript/always_track_local_variables</c> project setting.
    /// </summary>
    /// <remarks>
    /// May impact performance, especially for applications with frequent errors or deep call stacks.
    /// This setting controls GDScript error reporting, not .NET errors.
    /// </remarks>
    public bool IncludeVariables { get; set; } = false;

    /// <summary>
    /// Specifies the Godot logger events that are automatically captured as Sentry events.
    /// Accepts a single value or a bitwise combination of <see cref="GodotLoggerEventMask"/> masks.
    /// </summary>
    /// <remarks>
    /// <see cref="GodotLoggerEventMask.Message"/> has no effect here. To capture log messages,
    /// set it in <see cref="LogMask"/> and/or <see cref="BreadcrumbMask"/> instead.
    /// </remarks>
    public GodotLoggerEventMask EventMask { get; set; } = GodotLoggerEventMask.Error | GodotLoggerEventMask.Script | GodotLoggerEventMask.Shader;

    /// <summary>
    /// Specifies the Godot logger events that are automatically captured as Sentry breadcrumbs.
    /// Accepts a single value or a bitwise combination of <see cref="GodotLoggerEventMask"/> masks.
    /// </summary>
    public GodotLoggerEventMask BreadcrumbMask { get; set; } = GodotLoggerEventMask.Error | GodotLoggerEventMask.Warning | GodotLoggerEventMask.Script | GodotLoggerEventMask.Shader | GodotLoggerEventMask.Message;

    /// <summary>
    /// Specifies the Godot logger events that are automatically captured as Sentry logs.
    /// Accepts a single value or a bitwise combination of <see cref="GodotLoggerEventMask"/> masks.
    /// Empty by default, so no events are captured as logs.
    /// </summary>
    public GodotLoggerEventMask LogMask { get; set; } = GodotLoggerEventMask.None;

    /// <summary>
    /// Defines throttling limits for the error logger. These limits are used to prevent the SDK
    /// from sending too many non-critical and repeating error events. See <see cref="SentryLoggerLimits"/>.
    /// </summary>
    /// <remarks>
    /// This setting controls GDScript/engine error reporting, not .NET errors.
    /// </remarks>
    public SentryLoggerLimits Limits { get; set; } = new SentryLoggerLimits();
}

/// <summary>
/// Specifies throttling limits for the error logger.
/// These limits govern the behavior of throttling and are used to prevent the SDK from sending
/// too many non-critical and repeating error events.
/// </summary>
public sealed class SentryLoggerLimits
{
    /// <summary>
    /// Specifies the maximum number of error events to send per processed frame. If exceeded,
    /// no further errors will be captured until the next frame.
    /// </summary>
    public int EventsPerFrame { get; set; } = 5;

    /// <summary>
    /// Specifies the minimum time interval between two identical errors. If exceeded,
    /// no further errors from the same line of code with the identical message will be
    /// captured until the next interval. Set to zero to disable this limit.
    /// </summary>
    public TimeSpan RepeatedErrorWindow { get; set; } = TimeSpan.FromMilliseconds(1000);

    /// <summary>
    /// Specifies the maximum number of events allowed within a sliding time window
    /// of <see cref="ThrottleWindow"/>. If exceeded, errors will be captured as
    /// breadcrumbs only until capacity is freed.
    /// </summary>
    public int ThrottleEvents { get; set; } = 20;

    /// <summary>
    /// Specifies the time window for <see cref="ThrottleEvents"/>.
    /// Set to zero to disable this limit.
    /// </summary>
    public TimeSpan ThrottleWindow { get; set; } = TimeSpan.FromMilliseconds(10000);
}

/// <summary>
/// Contains configuration options that apply only when the project runs on Android, such as ANR (Application Not
/// Responding) detection. Access this configuration through <see cref="SentryGodotOptions.Android"/>.
/// </summary>
/// <seealso cref="SentryGodotOptions"/>
public sealed class SentryAndroidOptions
{
    /// <summary>
    /// Enables detection and reporting of ANR (Application Not Responding) errors. The SDK monitors the main thread
    /// for unresponsiveness and reports an event when an ANR occurs.
    /// </summary>
    /// <remarks>
    /// Android 11 and later use the system-based V2 implementation, while earlier versions use the watchdog-based V1
    /// implementation. See <see cref="AnrTimeoutInterval"/> and <see cref="AttachAnrThreadDump"/> for options specific
    /// to each implementation. On Apple platforms, <see cref="SentryGodotOptions.EnableAppHangTracking"/> configures the
    /// equivalent app hang detection.
    /// To learn more, visit <see href="https://docs.sentry.io/platforms/android/configuration/app-not-respond/">Application Not Responding documentation</see>.
    /// </remarks>
    public bool EnableAnrDetection { get; set; } = true;

    /// <summary>
    /// Specifies how long the main thread must stay blocked before the SDK reports an ANR.
    /// </summary>
    /// <remarks>
    /// Applies only when <see cref="EnableAnrDetection"/> is enabled, and only to the V1 implementation used on Android
    /// versions before 11. On Android 11 and later, the operating system determines when the application stops responding, so
    /// this value has no effect.
    /// </remarks>
    public TimeSpan AnrTimeoutInterval { get; set; } = TimeSpan.FromMilliseconds(5000);

    /// <summary>
    /// Attaches the operating system's thread dump to the ANR event as a plain-text attachment, adding detail for
    /// investigating where the application became unresponsive.
    /// </summary>
    /// <remarks>
    /// Applies only when <see cref="EnableAnrDetection"/> is enabled, and only to the V2 implementation used on Android
    /// 11 and later.
    /// </remarks>
    public bool AttachAnrThreadDump { get; set; } = false;
}

/// <summary>
/// Contains configuration options that apply only when the project runs on Apple platforms (iOS and macOS), such as
/// the MetricKit integration. Access this configuration through <see cref="SentryGodotOptions.Apple"/>.
/// </summary>
/// <seealso cref="SentryGodotOptions"/>
public sealed class SentryAppleOptions
{
    /// <summary>
    /// Enables the MetricKit integration, which reports hang, CPU exception, and disk write exception diagnostics
    /// collected by the operating system as Sentry events.
    /// </summary>
    /// <remarks>
    /// MetricKit is the recommended replacement for <see cref="SentryGodotOptions.EnableAppHangTracking"/>, which can
    /// report false positives. The two options are independent, so disable app hang tracking to rely on MetricKit
    /// alone. The operating system delivers MetricKit diagnostics in batches, typically at most once per day on a later
    /// launch, so they don't arrive in real time. Diagnostics are only collected on physical devices.
    /// To learn more, visit <see href="https://docs.sentry.io/platforms/apple/configuration/metric-kit/">MetricKit documentation</see>.
    /// </remarks>
    public bool EnableMetricKit { get; set; } = false;
}

/// <summary>
/// Contains configuration options for the crash reporter, an external program that the SDK launches after a crash.
/// In its dialog, the player reviews the report, adds a comment, and chooses whether to send it. Access this
/// configuration through <see cref="SentryGodotOptions.CrashReporter"/>.
/// </summary>
/// <remarks>
/// Configure these options in Project Settings under Sentry &gt; Crash Reporter, or override them in the
/// initialization callback passed to <see cref="SentrySdk.Init(Action{SentryGodotOptions})"/>. Each
/// <c>sentry/crash_reporter/path_&lt;platform&gt;_&lt;arch&gt;</c> project setting specifies the reporter executable
/// that export bundles for that target, as a <c>res://</c> or absolute path. An empty value means no reporter for that
/// target.
/// When the <c>sentry/crash_reporter/enabled</c> project setting is enabled, export copies the reporter beside the
/// game executable. If you enable the reporter in code instead, export doesn't include it, and you need to bundle it
/// with your game manually.
/// Each SDK release offers the prebuilt
/// <see href="https://github.com/getsentry/sentry-desktop-crash-reporter">Sentry Desktop Crash Reporter</see> as an
/// optional package, <c>sentry-godot-crash-reporter-&lt;version&gt;.zip</c>. To use it, unpack the package into your
/// project folder and set <see cref="Enabled"/> to <c>true</c>. No other configuration is needed.
/// Customize the dialog's appearance with options such as <see cref="WindowTitle"/>, <see cref="AccentColor"/>,
/// <see cref="LogoLightTheme"/>, and <see cref="Views"/>. They apply only to the Sentry Desktop Crash Reporter; custom
/// reporters may ignore them.
/// Applies only on Linux and Windows. Has no effect on other platforms. The SDK skips the crash reporter on headless
/// display servers.
/// To learn more, visit <see href="https://docs.sentry.io/platforms/godot/configuration/crash-reporter/">Crash Reporter documentation</see>.
/// </remarks>
/// <seealso cref="SentryGodotOptions"/>
public sealed class SentryCrashReporterOptions
{
    /// <summary>
    /// If enabled, the SDK launches the crash reporter executable after a crash. Set its location with
    /// <see cref="Path"/>.
    /// </summary>
    public bool Enabled { get; set; } = false;

    /// <summary>
    /// Path to the crash reporter executable: absolute, <c>user://</c>, or relative to the game executable's directory.
    /// </summary>
    /// <remarks>
    /// At initialization, the SDK loads this value from the <c>sentry/crash_reporter/path_&lt;platform&gt;_&lt;arch&gt;</c>
    /// project setting for the running platform and architecture. The SDK looks for a file with this name beside the
    /// game executable first, then at the path as given. If neither exists, the SDK prints a warning and continues
    /// without the crash reporter.
    /// </remarks>
    public string Path { get; set; } = "";

    /// <summary>
    /// Title of the crash reporter window. If empty, the reporter uses its default title.
    /// </summary>
    public string WindowTitle { get; set; } = "";

    /// <summary>
    /// Heading shown at the top of the crash reporter dialog. If empty, the reporter uses its default heading.
    /// </summary>
    public string HeaderText { get; set; } = "";

    /// <summary>
    /// Text shown under the heading of the crash reporter dialog. If empty, the reporter uses its default text.
    /// </summary>
    public string HeaderDescription { get; set; } = "";

    /// <summary>
    /// Label of the button that sends the report. If empty, the reporter uses its default label.
    /// </summary>
    public string SubmitButtonLabel { get; set; } = "";

    /// <summary>
    /// Label of the button that closes the dialog without sending the report. If empty, the reporter uses its default
    /// label.
    /// </summary>
    public string CancelButtonLabel { get; set; } = "";

    /// <summary>
    /// Accent color of buttons and highlights in the crash reporter dialog. If <c>null</c> or fully transparent, the
    /// reporter uses its default color.
    /// </summary>
    /// <remarks>
    /// The dialog shows any other color as opaque, whatever its alpha.
    /// </remarks>
    public System.Drawing.Color? AccentColor { get; set; }

    /// <summary>
    /// Path to a PNG image that replaces the logo in the crash reporter dialog when the system uses a light theme:
    /// absolute, <c>user://</c>, or relative to the game executable's directory. If empty, the reporter shows its
    /// default logo.
    /// </summary>
    /// <remarks>
    /// When the <c>sentry/crash_reporter/appearance/logo_light_theme</c> project setting is set, export copies the image
    /// beside the game executable. The SDK looks for a file with this name beside the game executable first, then at
    /// the path as given.
    /// </remarks>
    public string LogoLightTheme { get; set; } = "";

    /// <summary>
    /// Path to a PNG image that replaces the logo in the crash reporter dialog when the system uses a dark theme:
    /// absolute, <c>user://</c>, or relative to the game executable's directory. If empty, the reporter shows its
    /// default logo.
    /// </summary>
    /// <remarks>
    /// When the <c>sentry/crash_reporter/appearance/logo_dark_theme</c> project setting is set, export copies the image
    /// beside the game executable. The SDK looks for a file with this name beside the game executable first, then at
    /// the path as given.
    /// </remarks>
    public string LogoDarkTheme { get; set; } = "";

    /// <summary>
    /// If <c>false</c>, the player must send the report to close the crash reporter dialog. The dialog disables the
    /// window's close button and hides the cancel button.
    /// </summary>
    public bool WindowClosable { get; set; } = true;

    /// <summary>
    /// Tabs that the crash reporter dialog shows, listed in display order. If empty, the dialog shows all tabs in its
    /// default order.
    /// </summary>
    public IList<SentryCrashReporterView> Views { get; } = new List<SentryCrashReporterView>();
}

/// <summary>
/// Views of the crash reporter dialog.
/// </summary>
public enum SentryCrashReporterView
{
    /// <summary>Form where the player describes what happened before the crash and can add a name and contact email (optional).</summary>
    Feedback = 0,
    /// <summary>Tags of the crash event.</summary>
    Tags = 1,
    /// <summary>Contexts of the crash event.</summary>
    Contexts = 2,
    /// <summary>Additional data of the crash event.</summary>
    Extra = 3,
    /// <summary>SDK information of the crash event.</summary>
    Sdk = 4,
    /// <summary>User information of the crash event.</summary>
    User = 5,
    /// <summary>Files attached to the report.</summary>
    Attachments = 6,
    /// <summary>Stack traces of the crashed process.</summary>
    Stacktrace = 7,
    /// <summary>Raw contents of the report.</summary>
    Envelope = 8,
}
