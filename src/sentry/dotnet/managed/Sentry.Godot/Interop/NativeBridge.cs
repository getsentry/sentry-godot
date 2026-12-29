using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;
using System.Text.RegularExpressions;
using Sentry.Godot.Internal;
using Sentry.Protocol;

namespace Sentry.Godot.Interop;

/// <summary>
/// Handles native layer SDK operations via P/Invoke.
/// </summary>
internal static partial class NativeBridge
{
    internal const string Lib = "sentry-godot";

    private const int SizeOfChar32 = 4;

    [LibraryImport(Lib)]
    private static partial void csharp_interop_string_free(IntPtr handle);

    // Must match layout of GodotStringHandle in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private struct GodotStringHandle
    {
        public IntPtr Ptr;
        public long Len;
        public IntPtr Handle;

        public readonly unsafe string? TakeString()
        {
            try
            {
                if (Ptr == IntPtr.Zero)
                {
                    return null;
                }
                return Encoding.UTF32.GetString((byte*)Ptr, (int)Len * SizeOfChar32);
            }
            finally
            {
                csharp_interop_string_free(Handle);
            }
        }
    }

    // Must match layout of NativeArray in csharp_interop.cpp.
    // Cast Ptr to the concrete element type. Dispose frees the array.
    [StructLayout(LayoutKind.Sequential)]
    private struct NativeArray : IDisposable
    {
        public IntPtr Ptr;
        public int Count;

        public void Dispose()
        {
            if (Ptr != IntPtr.Zero)
            {
                csharp_interop_free_array(Ptr);
                Ptr = IntPtr.Zero;
            }
        }
    }

    // Must match layout of NativeTracePropagationTarget in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private struct NativeTracePropagationTarget
    {
        public GodotStringHandle Pattern;
        public byte IsRegex;
    }

    private static unsafe StringOrRegex[] TakeTracePropagationTargets(NativeArray array)
    {
        try
        {
            if (array.Ptr == IntPtr.Zero)
            {
                return [];
            }

            var patterns = new string[array.Count];
            var regexFlags = new bool[array.Count];
            var targets = (NativeTracePropagationTarget*)array.Ptr;
            for (int i = 0; i < array.Count; i++)
            {
                patterns[i] = targets[i].Pattern.TakeString() ?? "";
                regexFlags[i] = targets[i].IsRegex != 0;
            }

            var result = new List<StringOrRegex>(array.Count);
            for (int i = 0; i < array.Count; i++)
            {
                if (!regexFlags[i])
                {
                    result.Add(patterns[i]);
                    continue;
                }

                try
                {
                    result.Add(new Regex(patterns[i]));
                }
                catch (ArgumentException)
                {
                    GodotLog.Warn($"Sentry: Ignoring trace propagation target '{patterns[i]}' because it is not a valid .NET regular expression.");
                }
            }
            return result.ToArray();
        }
        finally
        {
            array.Dispose();
        }
    }

    private static unsafe SentryCrashReporterView[] TakeCrashReporterViews(NativeArray array)
    {
        try
        {
            if (array.Ptr == IntPtr.Zero)
            {
                return [];
            }

            var values = (int*)array.Ptr;
            var views = new SentryCrashReporterView[array.Count];
            for (int i = 0; i < array.Count; i++)
            {
                views[i] = (SentryCrashReporterView)values[i];
            }
            return views;
        }
        finally
        {
            array.Dispose();
        }
    }

    [LibraryImport(Lib)]
    private static partial void csharp_interop_free_array(IntPtr array);

    // Flags indicating which native-layer hooks are implemented in managed code.
    // Passed in ManagedOptions.defined_hooks during init to avoid crossing the managed boundary for unset hooks.
    // Must match ManagedDefinedHooks in csharp_interop.cpp.
    [Flags]
    private enum ManagedDefinedHooks : uint
    {
        None = 0,
        BeforeSend = 1 << 0,
        BeforeSendTransaction = 1 << 1,
    }

    private static ManagedDefinedHooks GetManagedDefinedHooks(SentryGodotOptions options)
    {
        var hooks = ManagedDefinedHooks.None;
        if (options.Native.BeforeSend is not null)
        {
            hooks |= ManagedDefinedHooks.BeforeSend;
        }
        if (options.Native.BeforeSendTransaction is not null)
        {
            hooks |= ManagedDefinedHooks.BeforeSendTransaction;
        }
        return hooks;
    }

    // Must match layout of AutoMetricsOptionsData in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private struct AutoMetricsOptionsData
    {
        public byte enable_frame_metrics;
        public byte enable_rendering_metrics;
        public byte enable_memory_metrics;
        public byte enable_network_metrics;
        public double frame_metrics_interval_sec;
        public double rendering_metrics_interval_sec;
        public double memory_metrics_interval_sec;
        public double network_metrics_interval_sec;
    }

    // Must match layout of LoggerLimitsData in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private struct LoggerLimitsData
    {
        public int events_per_frame;
        public int repeated_error_window_ms;
        public int throttle_events;
        public int throttle_window_ms;
    }

    // Must match layout of SessionReplayOptionsData in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private struct SessionReplayOptionsData
    {
        public double session_sample_rate;
        public double on_error_sample_rate;
        public int quality;
    }

    // Must match layout of AttachmentMeta in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private struct AttachmentMeta
    {
        public GodotStringHandle path;
        public GodotStringHandle filename;
        public GodotStringHandle content_type;
        public GodotStringHandle attachment_type;
    }

    // Must match layout of NativeOptionsData in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private struct NativeOptionsData
    {
        public int crash_reporting_mode;
        public int minidump_mode;
        public int thread_stackwalk_mode;
        public int crash_upload_mode;
    }

    // Must match layout of NativeOptions in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private struct NativeOptions
    {
        public NativeOptionsData native;
        public AutoMetricsOptionsData auto_metrics;
        public LoggerLimitsData logger_limits;
        public SessionReplayOptionsData session_replay;
        public GodotStringHandle dsn;
        public GodotStringHandle release;
        public GodotStringHandle dist;
        public GodotStringHandle environment;
        public byte debug;
        public int diagnostic_level;
        public double sample_rate;
        public double traces_sample_rate;
        public int max_breadcrumbs;
        public double shutdown_timeout_ms;
        public byte auto_session_tracking;
        public int session_tracking_interval_ms;
        public byte send_default_pii;
        public byte attach_log;
        public byte attach_scene_tree;
        public byte attach_screenshot;
        public int screenshot_level;
        public byte enable_app_hang_tracking;
        public int app_hang_timeout_ms;
        public byte logger_enabled;
        public byte logger_include_source_context;
        public byte logger_include_variables;
        public int logger_event_mask;
        public int logger_breadcrumb_mask;
        public int logger_log_mask;
        public byte android_enable_anr_detection;
        public int android_anr_timeout_interval_ms;
        public byte android_attach_anr_thread_dump;
        public byte apple_enable_metrickit;
        public byte crash_reporter_enabled;
        public GodotStringHandle crash_reporter_path;
        public GodotStringHandle crash_reporter_window_title;
        public GodotStringHandle crash_reporter_header_text;
        public GodotStringHandle crash_reporter_header_description;
        public GodotStringHandle crash_reporter_submit_button_label;
        public GodotStringHandle crash_reporter_cancel_button_label;
        public GodotStringHandle crash_reporter_logo_light_theme;
        public GodotStringHandle crash_reporter_logo_dark_theme;
        public NativeArray crash_reporter_views;
        public uint crash_reporter_accent_color;
        public byte crash_reporter_window_closable;
        public GodotStringHandle org_id;
        public NativeArray trace_propagation_targets;
        public byte propagate_traceparent;
    }

    // Must match layout of ManagedOptions in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private unsafe struct ManagedOptions
    {
        public NativeOptionsData native;
        public AutoMetricsOptionsData auto_metrics;
        public LoggerLimitsData logger_limits;
        public SessionReplayOptionsData session_replay;
        public char* dsn;
        public int dsn_len;
        public char* release;
        public int release_len;
        public char* dist;
        public int dist_len;
        public char* environment;
        public int environment_len;
        public byte debug;
        public int diagnostic_level;
        public double sample_rate;
        public double traces_sample_rate;
        public int max_breadcrumbs;
        public double shutdown_timeout_ms;
        public byte auto_session_tracking;
        public int session_tracking_interval_ms;
        public byte send_default_pii;
        public byte attach_log;
        public byte attach_scene_tree;
        public byte attach_screenshot;
        public int screenshot_level;
        public byte enable_app_hang_tracking;
        public int app_hang_timeout_ms;
        public byte logger_enabled;
        public byte logger_include_source_context;
        public byte logger_include_variables;
        public int logger_event_mask;
        public int logger_breadcrumb_mask;
        public int logger_log_mask;
        public uint defined_hooks;
        public byte android_enable_anr_detection;
        public int android_anr_timeout_interval_ms;
        public byte android_attach_anr_thread_dump;
        public byte apple_enable_metrickit;
        public byte crash_reporter_enabled;
        public char* crash_reporter_path;
        public int crash_reporter_path_len;
        public char* crash_reporter_window_title;
        public int crash_reporter_window_title_len;
        public char* crash_reporter_header_text;
        public int crash_reporter_header_text_len;
        public char* crash_reporter_header_description;
        public int crash_reporter_header_description_len;
        public char* crash_reporter_submit_button_label;
        public int crash_reporter_submit_button_label_len;
        public char* crash_reporter_cancel_button_label;
        public int crash_reporter_cancel_button_label_len;
        public char* crash_reporter_logo_light_theme;
        public int crash_reporter_logo_light_theme_len;
        public char* crash_reporter_logo_dark_theme;
        public int crash_reporter_logo_dark_theme_len;
        public int* crash_reporter_views;
        public int crash_reporter_views_count;
        public uint crash_reporter_accent_color;
        public byte crash_reporter_window_closable;
        public char* org_id;
        public int org_id_len;
        public ManagedTracePropagationTargets trace_propagation_targets;
        public byte propagate_traceparent;
    }

    [StructLayout(LayoutKind.Sequential)]
    private unsafe struct NativeTraceContext
    {
        public GodotStringHandle trace_id;
        public GodotStringHandle parent_span_id;
    }

    // Managed-owned string map for passing Dictionary<string, string> across P/Invoke.
    // Buffer layout: key1+val1+key2+val2... concatenated as UTF-16.
    // Lengths array: key1_len, val1_len, key2_len, val2_len, ... (2*pair_count entries).
    // Must match layout of ManagedStringMap in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private unsafe struct ManagedStringMap
    {
        public char* Buffer;
        public int* Lengths;
        public int PairCount;
    }

    // Managed-owned trace propagation targets for passing across P/Invoke.
    // Buffer layout: all patterns concatenated as UTF-16, with one length and regex flag per entry.
    // Must match layout of ManagedTracePropagationTargets in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private unsafe struct ManagedTracePropagationTargets
    {
        public char* Buffer;
        public int* Lengths;
        public byte* IsRegex;
        public int Count;
    }

    private delegate void ManagedStringMapAction(ManagedStringMap map);

    /// <summary>
    /// Marshals a dictionary into a stack-allocated interleaved buffer and passes the resulting struct to a native
    /// function call. The map is only valid for the duration of the call (owned by managed code).
    /// </summary>
    private static unsafe void MarshallStringMap(IReadOnlyDictionary<string, string>? dict, ManagedStringMapAction nativeFunc)
    {
        if (dict == null || dict.Count == 0)
        {
            nativeFunc(default);
            return;
        }

        int pairCount = dict.Count;
        Span<int> lengthSpan = pairCount * 2 <= 256
                ? stackalloc int[pairCount * 2]
                : new int[pairCount * 2];

        int totalChars = 0;
        foreach (var kv in dict)
        {
            totalChars += kv.Key.Length + kv.Value.Length;
        }

        // Allocate at least one char so `fixed` produces a non-null pointer for empty pairs.
        int bufferLen = Math.Max(totalChars, 1);
        Span<char> buffer = bufferLen <= 512
                ? stackalloc char[bufferLen]
                : new char[bufferLen];

        int i = 0;
        int pos = 0;
        foreach (var kv in dict)
        {
            lengthSpan[i++] = kv.Key.Length;
            lengthSpan[i++] = kv.Value.Length;
            kv.Key.AsSpan().CopyTo(buffer.Slice(pos));
            pos += kv.Key.Length;
            kv.Value.AsSpan().CopyTo(buffer.Slice(pos));
            pos += kv.Value.Length;
        }

        fixed (char* bufPtr = buffer)
        fixed (int* lenPtr = lengthSpan)
        {
            var map = new ManagedStringMap
            {
                Buffer = bufPtr,
                Lengths = lenPtr,
                PairCount = pairCount
            };
            nativeFunc(map);
        }
    }

    private static (char[] Buffer, int[] Lengths, byte[] IsRegex) MarshallTracePropagationTargets(IList<StringOrRegex> values)
    {
        int totalChars = 0;
        for (int i = 0; i < values.Count; i++)
        {
            totalChars += values[i]?.ToString()?.Length ?? 0;
        }

        var lengths = new int[values.Count];
        var isRegex = new byte[values.Count];
        var buffer = new char[Math.Max(totalChars, 1)];

        int position = 0;
        for (int i = 0; i < values.Count; i++)
        {
            string value = values[i]?.ToString() ?? "";
            lengths[i] = value.Length;
            isRegex[i] = (byte)(values[i]?.IsRegex == true ? 1 : 0);
            value.CopyTo(0, buffer, position, value.Length);
            position += value.Length;
        }
        return (buffer, lengths, isRegex);
    }

    // Must match ManagedFunctions struct in csharp_interop.cpp
    [StructLayout(LayoutKind.Sequential)]
    private unsafe struct ManagedFunctions
    {
        public delegate* unmanaged[Cdecl]<void> init;
        public delegate* unmanaged[Cdecl]<void> close;
        public delegate* unmanaged[Cdecl]<char*, int, char*, int, void> logger_error;
        public delegate* unmanaged[Cdecl]<char*, int, char*, int, char*, int, int, void> add_breadcrumb;
        public delegate* unmanaged[Cdecl]<char*, int, char*, int, void> set_tag;
        public delegate* unmanaged[Cdecl]<char*, int, void> remove_tag;
        public delegate* unmanaged[Cdecl]<char*, int, char*, int, char*, int, char*, int, void> set_user;
        public delegate* unmanaged[Cdecl]<void> remove_user;
        public delegate* unmanaged[Cdecl]<IntPtr, byte> process_native_event;
        public delegate* unmanaged[Cdecl]<IntPtr, byte> process_native_transaction;
        public delegate* unmanaged[Cdecl]<char*, int, char*, int, void> set_trace;
    }

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_register_managed_functions(
        ManagedFunctions functions);

    /// <summary>
    /// Checks whether the native interop library is loaded and exposes the expected symbol.
    /// Returns false when running outside the Godot/GDExtension host, so initialization can be skipped.
    /// </summary>
    public static bool IsNativeAvailable()
    {
        try
        {
            return NativeLibrary.TryGetExport(NativeLibResolver.Resolve(),
                nameof(csharp_interop_register_managed_functions), out _);
        }
        catch
        {
            return false;
        }
    }

    /// <summary>
    /// Registers managed functions that are called from native layer.
    /// </summary>
    public static unsafe void RegisterManagedFunctions()
    {
        csharp_interop_register_managed_functions(new ManagedFunctions
        {
            init = &InitCallback,
            close = &CloseCallback,
            logger_error = &LoggerErrorCallback,
            add_breadcrumb = &AddBreadcrumbCallback,
            set_tag = &SetTagCallback,
            remove_tag = &RemoveTagCallback,
            set_user = &SetUserCallback,
            remove_user = &RemoveUserCallback,
            process_native_event = &ProcessNativeEventCallback,
            process_native_transaction = &ProcessNativeTransactionCallback,
            set_trace = &SetTraceCallback,
        });
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(System.Runtime.CompilerServices.CallConvCdecl) })]
    private static void InitCallback()
    {
        try
        {
            SentrySdk.InitFromNative();
        }
        catch (Exception ex)
        {
            GodotLog.Error($"Failed to initialize Sentry .NET layer: {ex}");
        }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(System.Runtime.CompilerServices.CallConvCdecl) })]
    private static void CloseCallback()
    {
        try
        {
            SentrySdk.CloseFromNative();
        }
        catch (Exception ex)
        {
            GodotLog.Error($"Failed to close Sentry .NET layer: {ex}");
        }
    }

    private static Action<string, string>? _loggerErrorHandler;

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(System.Runtime.CompilerServices.CallConvCdecl) })]
    private static unsafe void LoggerErrorCallback(char* code, int codeLen, char* file, int fileLen)
    {
        try
        {
            _loggerErrorHandler?.Invoke(
                    new string(file, 0, fileLen),
                    new string(code, 0, codeLen));
        }
        catch (Exception ex)
        {
            GodotLog.Error($"Failed to forward Godot logger error to Sentry .NET layer: {ex}");
        }
    }

    public static unsafe void SetLoggerErrorHandler(Action<string, string> handler)
    {
        _loggerErrorHandler = handler;
    }

    public static unsafe void ClearLoggerErrorHandler()
    {
        _loggerErrorHandler = null;
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(System.Runtime.CompilerServices.CallConvCdecl) })]
    private static unsafe void AddBreadcrumbCallback(
        char* message, int messageLen,
        char* category, int categoryLen,
        char* type, int typeLen,
        int level
    )
    {
        try
        {
            using var _ = new GodotScopeObserver.SyncGuard();
            Sentry.Godot.SentrySdk.AddBreadcrumb(
                message: new string(message, 0, messageLen),
                category: new string(category, 0, categoryLen),
                level: level switch
                {
                    0 => BreadcrumbLevel.Debug,
                    1 => BreadcrumbLevel.Info,
                    2 => BreadcrumbLevel.Warning,
                    3 => BreadcrumbLevel.Error,
                    4 => BreadcrumbLevel.Fatal,
                    _ => BreadcrumbLevel.Info,
                },
                type: new string(type, 0, typeLen));
        }
        catch (Exception ex)
        {
            GodotLog.Error($"Failed to forward breadcrumb to Sentry .NET layer: {ex}");
        }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(System.Runtime.CompilerServices.CallConvCdecl) })]
    private static unsafe void SetTagCallback(
        char* key, int keyLen,
        char* value, int valueLen)
    {
        try
        {
            using var _ = new GodotScopeObserver.SyncGuard();
            Sentry.Godot.SentrySdk.SetTag(new string(key, 0, keyLen), new string(value, 0, valueLen));
        }
        catch (Exception ex)
        {
            GodotLog.Error($"Failed to forward set_tag to Sentry .NET layer: {ex}");
        }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(System.Runtime.CompilerServices.CallConvCdecl) })]
    private static unsafe void RemoveTagCallback(
        char* key, int keyLen)
    {
        try
        {
            using var _ = new GodotScopeObserver.SyncGuard();
            Sentry.Godot.SentrySdk.UnsetTag(new string(key, 0, keyLen));
        }
        catch (Exception ex)
        {
            GodotLog.Error($"Failed to forward remove_tag to Sentry .NET layer: {ex}");
        }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(System.Runtime.CompilerServices.CallConvCdecl) })]
    private static unsafe void SetUserCallback(
        char* id, int idLen,
        char* username, int usernameLen,
        char* email, int emailLen,
        char* ip, int ipLen)
    {
        try
        {
            using var _ = new GodotScopeObserver.SyncGuard();
            Sentry.Godot.SentrySdk.ConfigureScope(scope =>
            {
                scope.User = new Sentry.SentryUser
                {
                    Id = idLen > 0 ? new string(id, 0, idLen) : null,
                    Username = usernameLen > 0 ? new string(username, 0, usernameLen) : null,
                    Email = emailLen > 0 ? new string(email, 0, emailLen) : null,
                    IpAddress = ipLen > 0 ? new string(ip, 0, ipLen) : null,
                };
            });
        }
        catch (Exception ex)
        {
            GodotLog.Error($"Failed to forward set_user to Sentry .NET layer: {ex}");
        }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(System.Runtime.CompilerServices.CallConvCdecl) })]
    private static unsafe void RemoveUserCallback()
    {
        try
        {
            using var _ = new GodotScopeObserver.SyncGuard();
            Sentry.Godot.SentrySdk.ConfigureScope(scope =>
            {
                scope.User = new Sentry.SentryUser();
            });
        }
        catch (Exception ex)
        {
            GodotLog.Error($"Failed to forward remove_user to Sentry .NET layer: {ex}");
        }
    }

    [UnmanagedCallersOnly(CallConvs = new[] { typeof(System.Runtime.CompilerServices.CallConvCdecl) })]
    private static unsafe void SetTraceCallback(
        char* traceId, int traceIdLen,
        char* parentSpanId, int parentSpanIdLen)
    {
        try
        {
            using var _ = new GodotScopeObserver.SyncGuard();
            Sentry.Godot.SentrySdk.ContinueTrace(
                new SentryTraceHeader(
                    SentryId.Parse(new string(traceId, 0, traceIdLen)),
                    parentSpanIdLen > 0 ? SpanId.Parse(new string(parentSpanId, 0, parentSpanIdLen)) : SpanId.Empty,
                    isSampled: null),
                baggageHeader: null);
        }
        catch (Exception ex)
        {
            GodotLog.Error($"Failed to forward set_trace to Sentry .NET layer: {ex}");
        }
    }

    /// <remarks>
    /// Called by native for each native/engine event.
    /// Runs the options.Native.SetBeforeSend callback with a temporary event wrapper.
    /// Returns 1 to keep the event, 0 to discard.
    /// </remarks>
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(System.Runtime.CompilerServices.CallConvCdecl) })]
    private static byte ProcessNativeEventCallback(IntPtr eventHandle)
    {
        try
        {
            var callback = Sentry.Godot.SentrySdk.CurrentOptions?.Native.BeforeSend;
            if (callback is null)
            {
                return 1;
            }
            var result = callback(new SentryNativeEvent(eventHandle));
            return (byte)(result is null ? 0 : 1);
        }
        catch (Exception ex)
        {
            GodotLog.Error($"Error in options.Native.SetBeforeSend callback: {ex}");
            return 1;
        }
    }

    /// <remarks>
    /// Called by native for each native transaction.
    /// Runs the options.Native.SetBeforeSendTransaction callback with a temporary event wrapper.
    /// Returns 1 to keep the transaction, 0 to discard.
    /// </remarks>
    [UnmanagedCallersOnly(CallConvs = new[] { typeof(System.Runtime.CompilerServices.CallConvCdecl) })]
    private static byte ProcessNativeTransactionCallback(IntPtr eventHandle)
    {
        try
        {
            var callback = Sentry.Godot.SentrySdk.CurrentOptions?.Native.BeforeSendTransaction;
            if (callback is null)
            {
                return 1;
            }
            var result = callback(new SentryNativeEvent(eventHandle));
            return (byte)(result is null ? 0 : 1);
        }
        catch (Exception ex)
        {
            GodotLog.Error($"Error in options.Native.SetBeforeSendTransaction callback: {ex}");
            return 1;
        }
    }

    [LibraryImport(Lib)]
    private static unsafe partial NativeOptions csharp_interop_get_options();

    [LibraryImport(Lib)]
    private static unsafe partial NativeOptions csharp_interop_get_options_defaults();

    private static void ApplyNativeOptions(NativeOptions data, SentryGodotOptions opts)
    {
        opts.Native.CrashReportingMode = (SentryCrashReportingMode)data.native.crash_reporting_mode;
        opts.Native.MinidumpMode = (SentryMinidumpMode)data.native.minidump_mode;
        opts.Native.ThreadStackwalkMode = (SentryThreadStackwalkMode)data.native.thread_stackwalk_mode;
        opts.Native.CrashUploadMode = (SentryCrashUploadMode)data.native.crash_upload_mode;
        opts.AutoMetrics.EnableFrameMetrics = data.auto_metrics.enable_frame_metrics != 0;
        opts.AutoMetrics.EnableRenderingMetrics = data.auto_metrics.enable_rendering_metrics != 0;
        opts.AutoMetrics.EnableMemoryMetrics = data.auto_metrics.enable_memory_metrics != 0;
        opts.AutoMetrics.EnableNetworkMetrics = data.auto_metrics.enable_network_metrics != 0;
        opts.AutoMetrics.FrameMetricsIntervalSec = data.auto_metrics.frame_metrics_interval_sec;
        opts.AutoMetrics.RenderingMetricsIntervalSec = data.auto_metrics.rendering_metrics_interval_sec;
        opts.AutoMetrics.MemoryMetricsIntervalSec = data.auto_metrics.memory_metrics_interval_sec;
        opts.AutoMetrics.NetworkMetricsIntervalSec = data.auto_metrics.network_metrics_interval_sec;
        opts.GodotLogger.Limits = new SentryLoggerLimits
        {
            EventsPerFrame = data.logger_limits.events_per_frame,
            RepeatedErrorWindow = TimeSpan.FromMilliseconds(data.logger_limits.repeated_error_window_ms),
            ThrottleEvents = data.logger_limits.throttle_events,
            ThrottleWindow = TimeSpan.FromMilliseconds(data.logger_limits.throttle_window_ms),
        };
        opts.Experimental.SessionReplay.SessionSampleRate = data.session_replay.session_sample_rate;
        opts.Experimental.SessionReplay.OnErrorSampleRate = data.session_replay.on_error_sample_rate;
        opts.Experimental.SessionReplay.Quality = (SentryReplayQuality)data.session_replay.quality;
        opts.Dsn = data.dsn.TakeString() ?? "";
        opts.Release = data.release.TakeString();
        opts.Distribution = data.dist.TakeString();
        opts.Environment = data.environment.TakeString();
        opts.Debug = data.debug != 0;
        opts.DiagnosticLevel = (SentryLevel)data.diagnostic_level;
        opts.SampleRate = (float)data.sample_rate;
        opts.TracesSampleRate = data.traces_sample_rate;
        opts.MaxBreadcrumbs = data.max_breadcrumbs;
        opts.ShutdownTimeout = TimeSpan.FromMilliseconds(data.shutdown_timeout_ms);
        opts.AutoSessionTracking = data.auto_session_tracking != 0;
        opts.AutoSessionTrackingInterval = TimeSpan.FromMilliseconds(data.session_tracking_interval_ms);
        opts.SendDefaultPii = data.send_default_pii != 0;
        opts.AttachLog = data.attach_log != 0;
        opts.AttachSceneTree = data.attach_scene_tree != 0;
        opts.AttachScreenshot = data.attach_screenshot != 0;
        opts.ScreenshotLevel = (SentryLevel)data.screenshot_level;
        opts.EnableAppHangTracking = data.enable_app_hang_tracking != 0;
        opts.AppHangTimeout = TimeSpan.FromMilliseconds(data.app_hang_timeout_ms);
        opts.GodotLogger.Enabled = data.logger_enabled != 0;
        opts.GodotLogger.IncludeSourceContext = data.logger_include_source_context != 0;
        opts.GodotLogger.IncludeVariables = data.logger_include_variables != 0;
        opts.GodotLogger.EventMask = (GodotLoggerEventMask)data.logger_event_mask;
        opts.GodotLogger.BreadcrumbMask = (GodotLoggerEventMask)data.logger_breadcrumb_mask;
        opts.GodotLogger.LogMask = (GodotLoggerEventMask)data.logger_log_mask;
        opts.Android.EnableAnrDetection = data.android_enable_anr_detection != 0;
        opts.Android.AnrTimeoutInterval = TimeSpan.FromMilliseconds(data.android_anr_timeout_interval_ms);
        opts.Android.AttachAnrThreadDump = data.android_attach_anr_thread_dump != 0;
        opts.Apple.EnableMetricKit = data.apple_enable_metrickit != 0;
        opts.CrashReporter.Enabled = data.crash_reporter_enabled != 0;
        opts.CrashReporter.Path = data.crash_reporter_path.TakeString() ?? "";
        opts.CrashReporter.WindowTitle = data.crash_reporter_window_title.TakeString() ?? "";
        opts.CrashReporter.HeaderText = data.crash_reporter_header_text.TakeString() ?? "";
        opts.CrashReporter.HeaderDescription = data.crash_reporter_header_description.TakeString() ?? "";
        opts.CrashReporter.SubmitButtonLabel = data.crash_reporter_submit_button_label.TakeString() ?? "";
        opts.CrashReporter.CancelButtonLabel = data.crash_reporter_cancel_button_label.TakeString() ?? "";
        opts.CrashReporter.LogoLightTheme = data.crash_reporter_logo_light_theme.TakeString() ?? "";
        opts.CrashReporter.LogoDarkTheme = data.crash_reporter_logo_dark_theme.TakeString() ?? "";
        opts.CrashReporter.Views.Clear();
        foreach (var view in TakeCrashReporterViews(data.crash_reporter_views))
        {
            opts.CrashReporter.Views.Add(view);
        }
        opts.CrashReporter.AccentColor = ColorFromRgba(data.crash_reporter_accent_color);
        opts.CrashReporter.WindowClosable = data.crash_reporter_window_closable != 0;
        opts.OrgId = data.org_id.TakeString();
        opts.TracePropagationTargets.Clear();
        foreach (StringOrRegex target in TakeTracePropagationTargets(data.trace_propagation_targets))
        {
            opts.TracePropagationTargets.Add(target);
        }
        opts.PropagateTraceparent = data.propagate_traceparent != 0;
    }

    public static void ApplyNativeOptions(SentryGodotOptions opts)
    {
        ApplyNativeOptions(csharp_interop_get_options(), opts);
    }

    public static void ApplyNativeOptionsDefaults(SentryGodotOptions opts)
    {
        ApplyNativeOptions(csharp_interop_get_options_defaults(), opts);
    }

    [LibraryImport(Lib)]
    private static partial NativeArray csharp_interop_get_default_attachments();

    /// <summary>
    /// Adds default attachments resolved by the native layer after init() to the managed options.
    /// </summary>
    public static unsafe void FetchDefaultAttachments(SentryGodotOptions opts)
    {
        using var result = csharp_interop_get_default_attachments();
        if (result.Ptr == IntPtr.Zero)
        {
            return;
        }
        var p = (AttachmentMeta*)result.Ptr;
        for (int i = 0; i < result.Count; ++i)
        {
            string? path = p[i].path.TakeString();
            string? filename = p[i].filename.TakeString();
            string? contentType = p[i].content_type.TakeString();
            string? attachmentType = p[i].attachment_type.TakeString();

            if (path is null)
            {
                // Only file-based default attachments are supported.
                continue;
            }
            opts.AddDefaultAttachment(new SentryAttachment(
                type: attachmentType switch
                {
                    "event.view_hierarchy" => AttachmentType.ViewHierarchy,
                    _ => AttachmentType.Default,
                },
                content: new FileAttachmentContent(path),
                fileName: String.IsNullOrEmpty(filename)
                        ? System.IO.Path.GetFileName(path)
                        : filename,
                contentType: contentType
            ));
        }
    }

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_detect_environment();

    public static unsafe string? DetectEnvironment()
    {
        return csharp_interop_detect_environment().TakeString();
    }

    [LibraryImport(Lib)]
    private static unsafe partial NativeTraceContext csharp_interop_get_trace_context();

    public static unsafe (string? traceId, string? parentSpanId) GetTraceContext()
    {
        var nativeContext = csharp_interop_get_trace_context();
        return (nativeContext.trace_id.TakeString(), nativeContext.parent_span_id.TakeString());
    }

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_get_app_name();

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_get_app_version();

    public static string GetAppName()
    {
        return csharp_interop_get_app_name().TakeString() ?? "";
    }

    public static string GetAppVersion()
    {
        return csharp_interop_get_app_version().TakeString() ?? "";
    }

    [LibraryImport(Lib)]
    private static unsafe partial byte csharp_interop_sdk_is_enabled();

    public static bool IsEnabled()
    {
        return csharp_interop_sdk_is_enabled() != 0;
    }

    [LibraryImport(Lib)]
    private static partial byte csharp_interop_is_main_thread();

    public static bool IsMainThread()
    {
        return csharp_interop_is_main_thread() != 0;
    }

    [LibraryImport(Lib)]
    private static unsafe partial byte csharp_interop_is_debugger_active();

    public static bool IsDebuggerActive()
    {
        return csharp_interop_is_debugger_active() != 0;
    }

    [LibraryImport(Lib)]
    private static unsafe partial byte csharp_interop_is_android();

    public static bool IsAndroid()
    {
        return csharp_interop_is_android() != 0;
    }

    // Must match layout of AssemblyHandle in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    internal struct AssemblyHandle
    {
        public IntPtr Handle;
        public long Length;
    }

    [LibraryImport(Lib)]
    private static unsafe partial AssemblyHandle csharp_interop_open_managed_assembly(char* name, int nameLen);

    [LibraryImport(Lib)]
    private static unsafe partial long csharp_interop_read_managed_assembly(IntPtr handle, long offset, long count, byte* dst);

    [LibraryImport(Lib)]
    private static partial void csharp_interop_close_managed_assembly(IntPtr handle);

    /// <summary>
    /// Opens managed assembly by name from Godot's virtual filesystem as a seekable handle.
    /// Returns null handle with zero length if the assembly was not found.
    /// </summary>
    public static unsafe AssemblyHandle OpenManagedAssembly(string assemblyName)
    {
        fixed (char* namePtr = assemblyName)
        {
            return csharp_interop_open_managed_assembly(namePtr, assemblyName.Length);
        }
    }

    /// <summary>
    /// Reads bytes from an open assembly handle at specified offset into destination.
    /// Returns the number of bytes read, which may be less than requested at EOF.
    /// </summary>
    public static unsafe int ReadManagedAssembly(IntPtr handle, long offset, Span<byte> destination)
    {
        if (handle == IntPtr.Zero || destination.IsEmpty)
        {
            return 0;
        }
        fixed (byte* dstPtr = destination)
        {
            return (int)csharp_interop_read_managed_assembly(handle, offset, destination.Length, dstPtr);
        }
    }

    /// <summary>
    /// Closes a managed assembly handle opened by <see cref="OpenManagedAssembly"/>.
    /// </summary>
    public static void CloseManagedAssembly(IntPtr handle)
    {
        if (handle != IntPtr.Zero)
        {
            csharp_interop_close_managed_assembly(handle);
        }
    }

    // Must match layout of CocoaDebugImageEntry in csharp_interop.cpp.
    [StructLayout(LayoutKind.Sequential)]
    private struct CocoaDebugImageEntry
    {
        public GodotStringHandle code_file;
        public GodotStringHandle debug_id;
        public long image_address;
        public long image_size;
    }

    [LibraryImport(Lib)]
    private static unsafe partial int csharp_interop_get_cocoa_debug_images(
            long* addresses, int addressesCount,
            CocoaDebugImageEntry* entries, int entriesCapacity);

    /// <summary>
    /// Resolves Mach-O debug images for the given image base addresses from the
    /// Cocoa SDK's in-process cache.
    /// Used to populate debug_meta.images for NativeAOT frames on iOS, which
    /// sentry-dotnet would otherwise leave empty for our TFM-neutral build.
    /// </summary>
    public static unsafe List<DebugImage> GetCocoaDebugImages(IReadOnlyCollection<long> imageAddresses)
    {
        var result = new List<DebugImage>();
        int count = imageAddresses.Count;
        if (count == 0)
        {
            return result;
        }

        Span<long> addresses = count <= 64
                ? stackalloc long[count]
                : new long[count];
        int i = 0;
        foreach (var addr in imageAddresses)
        {
            addresses[i++] = addr;
        }

        Span<CocoaDebugImageEntry> entries = count <= 16
                ? stackalloc CocoaDebugImageEntry[count]
                : new CocoaDebugImageEntry[count];

        int written;
        fixed (long* addressesPtr = addresses)
        fixed (CocoaDebugImageEntry* entriesPtr = entries)
        {
            written = csharp_interop_get_cocoa_debug_images(addressesPtr, count, entriesPtr, count);
        }

        for (int j = 0; j < written; ++j)
        {
            ref CocoaDebugImageEntry entry = ref entries[j];
            string? codeFile = entry.code_file.TakeString();
            string? debugId = entry.debug_id.TakeString();
            result.Add(new DebugImage
            {
                Type = "macho",
                ImageAddress = entry.image_address,
                ImageSize = entry.image_size != 0 ? entry.image_size : null,
                DebugId = string.IsNullOrEmpty(debugId) ? null : debugId,
                CodeFile = string.IsNullOrEmpty(codeFile) ? null : codeFile,
            });
        }
        return result;
    }

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_sdk_init(ManagedOptions opts);

    // Colors cross the boundary as RGBA, where zero alpha stands for no color.
    private static System.Drawing.Color? ColorFromRgba(uint rgba)
    {
        var alpha = (int)(rgba & 0xFF);
        return alpha == 0
            ? null
            : System.Drawing.Color.FromArgb(alpha, (int)(rgba >> 24), (int)((rgba >> 16) & 0xFF), (int)((rgba >> 8) & 0xFF));
    }

    private static uint ColorToRgba(System.Drawing.Color? color)
    {
        return color is { } c
            ? ((uint)c.R << 24) | ((uint)c.G << 16) | ((uint)c.B << 8) | c.A
            : 0;
    }

    public static unsafe void InitNativeSdk(SentryGodotOptions opts)
    {
        var dsn = opts.Dsn ?? "";
        var release = opts.Release ?? "";
        var dist = opts.Distribution ?? "";
        var env = opts.Environment ?? "";
        var orgId = opts.OrgId ?? "";
        var crashReporterPath = opts.CrashReporter.Path ?? "";
        var crashReporterWindowTitle = opts.CrashReporter.WindowTitle ?? "";
        var crashReporterHeaderText = opts.CrashReporter.HeaderText ?? "";
        var crashReporterHeaderDescription = opts.CrashReporter.HeaderDescription ?? "";
        var crashReporterSubmitButtonLabel = opts.CrashReporter.SubmitButtonLabel ?? "";
        var crashReporterCancelButtonLabel = opts.CrashReporter.CancelButtonLabel ?? "";
        var crashReporterLogoLightTheme = opts.CrashReporter.LogoLightTheme ?? "";
        var crashReporterLogoDarkTheme = opts.CrashReporter.LogoDarkTheme ?? "";
        var crashReporterViews = new int[opts.CrashReporter.Views.Count];
        for (int i = 0; i < crashReporterViews.Length; i++)
        {
            crashReporterViews[i] = (int)opts.CrashReporter.Views[i];
        }
        var (tracePropagationTargetsBuffer, tracePropagationTargetsLengths, tracePropagationTargetsIsRegex) =
                MarshallTracePropagationTargets(opts.TracePropagationTargets);

        fixed (char* dsnPtr = dsn)
        fixed (char* relPtr = release)
        fixed (char* distPtr = dist)
        fixed (char* envPtr = env)
        fixed (char* orgIdPtr = orgId)
        fixed (char* crashReporterPathPtr = crashReporterPath)
        fixed (char* crashReporterWindowTitlePtr = crashReporterWindowTitle)
        fixed (char* crashReporterHeaderTextPtr = crashReporterHeaderText)
        fixed (char* crashReporterHeaderDescriptionPtr = crashReporterHeaderDescription)
        fixed (char* crashReporterSubmitButtonLabelPtr = crashReporterSubmitButtonLabel)
        fixed (char* crashReporterCancelButtonLabelPtr = crashReporterCancelButtonLabel)
        fixed (char* crashReporterLogoLightThemePtr = crashReporterLogoLightTheme)
        fixed (char* crashReporterLogoDarkThemePtr = crashReporterLogoDarkTheme)
        fixed (int* crashReporterViewsPtr = crashReporterViews)
        fixed (char* tracePropagationTargetsPtr = tracePropagationTargetsBuffer)
        fixed (int* tracePropagationTargetLengthsPtr = tracePropagationTargetsLengths)
        fixed (byte* tracePropagationTargetsIsRegexPtr = tracePropagationTargetsIsRegex)
        {
            var managed = new ManagedOptions
            {
                native = new NativeOptionsData
                {
                    crash_reporting_mode = (int)opts.Native.CrashReportingMode,
                    minidump_mode = (int)opts.Native.MinidumpMode,
                    thread_stackwalk_mode = (int)opts.Native.ThreadStackwalkMode,
                    crash_upload_mode = (int)opts.Native.CrashUploadMode,
                },
                auto_metrics = new AutoMetricsOptionsData
                {
                    enable_frame_metrics = (byte)(opts.AutoMetrics.EnableFrameMetrics ? 1 : 0),
                    enable_rendering_metrics = (byte)(opts.AutoMetrics.EnableRenderingMetrics ? 1 : 0),
                    enable_memory_metrics = (byte)(opts.AutoMetrics.EnableMemoryMetrics ? 1 : 0),
                    enable_network_metrics = (byte)(opts.AutoMetrics.EnableNetworkMetrics ? 1 : 0),
                    frame_metrics_interval_sec = opts.AutoMetrics.FrameMetricsIntervalSec,
                    rendering_metrics_interval_sec = opts.AutoMetrics.RenderingMetricsIntervalSec,
                    memory_metrics_interval_sec = opts.AutoMetrics.MemoryMetricsIntervalSec,
                    network_metrics_interval_sec = opts.AutoMetrics.NetworkMetricsIntervalSec,
                },
                logger_limits = new LoggerLimitsData
                {
                    events_per_frame = opts.GodotLogger.Limits.EventsPerFrame,
                    repeated_error_window_ms = (int)opts.GodotLogger.Limits.RepeatedErrorWindow.TotalMilliseconds,
                    throttle_events = opts.GodotLogger.Limits.ThrottleEvents,
                    throttle_window_ms = (int)opts.GodotLogger.Limits.ThrottleWindow.TotalMilliseconds,
                },
                session_replay = new SessionReplayOptionsData
                {
                    session_sample_rate = opts.Experimental.SessionReplay.SessionSampleRate,
                    on_error_sample_rate = opts.Experimental.SessionReplay.OnErrorSampleRate,
                    quality = (int)opts.Experimental.SessionReplay.Quality,
                },
                dsn = dsnPtr,
                dsn_len = dsn.Length,
                release = relPtr,
                release_len = release.Length,
                dist = distPtr,
                dist_len = dist.Length,
                environment = envPtr,
                environment_len = env.Length,
                debug = (byte)(opts.Debug ? 1 : 0),
                diagnostic_level = (int)opts.DiagnosticLevel,
                sample_rate = opts.SampleRate ?? 1.0,
                traces_sample_rate = opts.TracesSampleRate ?? 0.0,
                max_breadcrumbs = opts.MaxBreadcrumbs,
                shutdown_timeout_ms = opts.ShutdownTimeout.TotalMilliseconds,
                auto_session_tracking = (byte)(opts.AutoSessionTracking ? 1 : 0),
                session_tracking_interval_ms = (int)opts.AutoSessionTrackingInterval.TotalMilliseconds,
                send_default_pii = (byte)(opts.SendDefaultPii ? 1 : 0),
                attach_log = (byte)(opts.AttachLog ? 1 : 0),
                attach_scene_tree = (byte)(opts.AttachSceneTree ? 1 : 0),
                attach_screenshot = (byte)(opts.AttachScreenshot ? 1 : 0),
                screenshot_level = (int)opts.ScreenshotLevel,
                enable_app_hang_tracking = (byte)(opts.EnableAppHangTracking ? 1 : 0),
                app_hang_timeout_ms = (int)opts.AppHangTimeout.TotalMilliseconds,
                logger_enabled = (byte)(opts.GodotLogger.Enabled ? 1 : 0),
                logger_include_source_context = (byte)(opts.GodotLogger.IncludeSourceContext ? 1 : 0),
                logger_include_variables = (byte)(opts.GodotLogger.IncludeVariables ? 1 : 0),
                logger_event_mask = (int)opts.GodotLogger.EventMask,
                logger_breadcrumb_mask = (int)opts.GodotLogger.BreadcrumbMask,
                logger_log_mask = (int)opts.GodotLogger.LogMask,
                defined_hooks = (uint)GetManagedDefinedHooks(opts),
                android_enable_anr_detection = (byte)(opts.Android.EnableAnrDetection ? 1 : 0),
                android_anr_timeout_interval_ms = (int)opts.Android.AnrTimeoutInterval.TotalMilliseconds,
                android_attach_anr_thread_dump = (byte)(opts.Android.AttachAnrThreadDump ? 1 : 0),
                apple_enable_metrickit = (byte)(opts.Apple.EnableMetricKit ? 1 : 0),
                crash_reporter_enabled = (byte)(opts.CrashReporter.Enabled ? 1 : 0),
                crash_reporter_path = crashReporterPathPtr,
                crash_reporter_path_len = crashReporterPath.Length,
                crash_reporter_window_title = crashReporterWindowTitlePtr,
                crash_reporter_window_title_len = crashReporterWindowTitle.Length,
                crash_reporter_header_text = crashReporterHeaderTextPtr,
                crash_reporter_header_text_len = crashReporterHeaderText.Length,
                crash_reporter_header_description = crashReporterHeaderDescriptionPtr,
                crash_reporter_header_description_len = crashReporterHeaderDescription.Length,
                crash_reporter_submit_button_label = crashReporterSubmitButtonLabelPtr,
                crash_reporter_submit_button_label_len = crashReporterSubmitButtonLabel.Length,
                crash_reporter_cancel_button_label = crashReporterCancelButtonLabelPtr,
                crash_reporter_cancel_button_label_len = crashReporterCancelButtonLabel.Length,
                crash_reporter_logo_light_theme = crashReporterLogoLightThemePtr,
                crash_reporter_logo_light_theme_len = crashReporterLogoLightTheme.Length,
                crash_reporter_logo_dark_theme = crashReporterLogoDarkThemePtr,
                crash_reporter_logo_dark_theme_len = crashReporterLogoDarkTheme.Length,
                crash_reporter_views = crashReporterViewsPtr,
                crash_reporter_views_count = crashReporterViews.Length,
                crash_reporter_accent_color = ColorToRgba(opts.CrashReporter.AccentColor),
                crash_reporter_window_closable = (byte)(opts.CrashReporter.WindowClosable ? 1 : 0),
                org_id = orgIdPtr,
                org_id_len = orgId.Length,
                trace_propagation_targets = new ManagedTracePropagationTargets
                {
                    Buffer = tracePropagationTargetsPtr,
                    Lengths = tracePropagationTargetLengthsPtr,
                    IsRegex = tracePropagationTargetsIsRegexPtr,
                    Count = tracePropagationTargetsLengths.Length,
                },
                propagate_traceparent = (byte)(opts.PropagateTraceparent ? 1 : 0),
            };
            csharp_interop_sdk_init(managed);
        }
    }

    [LibraryImport(Lib)]
    private static partial void csharp_interop_sdk_close();

    public static void CloseNativeSdk()
    {
        csharp_interop_sdk_close();
    }

    [LibraryImport(Lib)]
    private static partial void csharp_interop_sdk_start_session();

    public static void StartSession() => csharp_interop_sdk_start_session();

    [LibraryImport(Lib)]
    private static partial void csharp_interop_sdk_end_session();

    public static void EndSession() => csharp_interop_sdk_end_session();

    [LibraryImport(Lib)]
    private static partial void csharp_interop_process_default_attachments(int level);

    public static void ProcessDefaultAttachments(SentryLevel level)
    {
        csharp_interop_process_default_attachments((int)level);
    }

    /// <remarks>
    /// Returns compile-time literal - don't free!
    /// </remarks>
    [LibraryImport(Lib)]
    private static partial IntPtr csharp_interop_get_sdk_version();

    public static string GetSdkVersion()
    {
        return Marshal.PtrToStringUTF8(csharp_interop_get_sdk_version()) ?? "0.0.0";
    }

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_log(int level, char* msg, int len);

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_push_warning(char* msg, int len);

    public static unsafe void PushWarning(string message)
    {
        fixed (char* ptr = message)
        {
            csharp_interop_push_warning(ptr, message.Length);
        }
    }

    public static unsafe void Log(SentryLevel level, string message)
    {
        fixed (char* ptr = message)
        {
            csharp_interop_log((int)level, ptr, message.Length);
        }
    }

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_sdk_add_breadcrumb(
            char* message, int messageLen,
            char* category, int categoryLen,
            char* type, int typeLen,
            int level,
            ManagedStringMap data);

    public static unsafe void AddBreadcrumb(Breadcrumb breadcrumb)
    {
        var msg = breadcrumb.Message ?? "";
        var cat = breadcrumb.Category ?? "";
        var type = breadcrumb.Type ?? "";
        int level = breadcrumb.Level switch
        {
            BreadcrumbLevel.Debug => 0,
            BreadcrumbLevel.Info => 1,
            BreadcrumbLevel.Warning => 2,
            BreadcrumbLevel.Error => 3,
            BreadcrumbLevel.Fatal => 4,
            _ => 1,
        };

        MarshallStringMap(breadcrumb.Data, map =>
        {
            fixed (char* msgPtr = msg)
            fixed (char* catPtr = cat)
            fixed (char* typePtr = type)
            {
                csharp_interop_sdk_add_breadcrumb(
                        msgPtr, msg.Length,
                        catPtr, cat.Length,
                        typePtr, type.Length,
                        level, map);
            }
        });
    }

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_sdk_set_tag(
            char* key, int keyLen, char* value, int valueLen);

    public static unsafe void SetTag(string key, string value)
    {
        fixed (char* keyPtr = key)
        fixed (char* valPtr = value)
        {
            csharp_interop_sdk_set_tag(keyPtr, key.Length, valPtr, value.Length);
        }
    }

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_sdk_remove_tag(
            char* key, int keyLen);

    public static unsafe void RemoveTag(string key)
    {
        fixed (char* keyPtr = key)
        {
            csharp_interop_sdk_remove_tag(keyPtr, key.Length);
        }
    }

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_sdk_remove_user();

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_sdk_set_user(
            char* id, int idLen, char* username, int usernameLen, char* email, int emailLen, char* ipAddress, int ipAddressLen);

    public static unsafe void SetUser(SentryUser? user)
    {
        if (user is null)
        {
            csharp_interop_sdk_remove_user();
        }
        else
        {
            var username = user.Username ?? "";
            var email = user.Email ?? "";
            var id = user.Id ?? "";
            var ipAddress = user.IpAddress ?? "";

            fixed (char* usernamePtr = username)
            fixed (char* emailPtr = email)
            fixed (char* idPtr = id)
            fixed (char* ipAddressPtr = ipAddress)
            {
                csharp_interop_sdk_set_user(
                        idPtr, id.Length,
                        usernamePtr, username.Length,
                        emailPtr, email.Length,
                        ipAddressPtr, ipAddress.Length);
            }
        }
    }

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_sdk_set_trace(
            char* traceId, int traceIdLen, char* parentSpanId, int parentSpanIdLen);

    public static unsafe void SetTrace(string traceId, string parentSpanId)
    {
        fixed (char* traceIdPtr = traceId)
        fixed (char* parentSpanIdPtr = parentSpanId)
        {
            csharp_interop_sdk_set_trace(traceIdPtr, traceId.Length, parentSpanIdPtr, parentSpanId.Length);
        }
    }

    // Native event accessors used by SentryNativeEvent during the options.Native.SetBeforeSend callback.
    // The handle is a native SentryEvent pointer, valid only for the duration of the callback.

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_event_get_id(IntPtr handle);

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_event_get_platform(IntPtr handle);

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_event_get_message(IntPtr handle);

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_event_set_message(IntPtr handle, char* value, int valueLen);

    [LibraryImport(Lib)]
    private static partial int csharp_interop_event_get_level(IntPtr handle);

    [LibraryImport(Lib)]
    private static partial void csharp_interop_event_set_level(IntPtr handle, int level);

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_event_get_logger(IntPtr handle);

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_event_set_logger(IntPtr handle, char* value, int valueLen);

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_event_get_release(IntPtr handle);

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_event_set_release(IntPtr handle, char* value, int valueLen);

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_event_get_dist(IntPtr handle);

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_event_set_dist(IntPtr handle, char* value, int valueLen);

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_event_get_environment(IntPtr handle);

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_event_set_environment(IntPtr handle, char* value, int valueLen);

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_event_get_tag(IntPtr handle, char* key, int keyLen);

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_event_set_tag(IntPtr handle, char* key, int keyLen, char* value, int valueLen);

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_event_remove_tag(IntPtr handle, char* key, int keyLen);

    [LibraryImport(Lib)]
    private static partial int csharp_interop_event_get_exception_count(IntPtr handle);

    [LibraryImport(Lib)]
    private static unsafe partial GodotStringHandle csharp_interop_event_get_exception_value(IntPtr handle, int index);

    [LibraryImport(Lib)]
    private static unsafe partial void csharp_interop_event_set_exception_value(IntPtr handle, int index, char* value, int valueLen);

    // Helper for setting a native string property by pinning the managed string for the duration of the call.
    private static unsafe void EventSetStringProperty(IntPtr handle, string value, delegate*<IntPtr, char*, int, void> nativeSetter)
    {
        fixed (char* ptr = value)
        {
            nativeSetter(handle, ptr, value.Length);
        }
    }

    public static string? EventGetId(IntPtr handle) => csharp_interop_event_get_id(handle).TakeString();

    public static string? EventGetPlatform(IntPtr handle) => csharp_interop_event_get_platform(handle).TakeString();

    public static string? EventGetMessage(IntPtr handle) => csharp_interop_event_get_message(handle).TakeString();

    public static unsafe void EventSetMessage(IntPtr handle, string value)
        => EventSetStringProperty(handle, value, &csharp_interop_event_set_message);

    public static int EventGetLevel(IntPtr handle) => csharp_interop_event_get_level(handle);

    public static void EventSetLevel(IntPtr handle, int level) => csharp_interop_event_set_level(handle, level);

    public static string? EventGetLogger(IntPtr handle) => csharp_interop_event_get_logger(handle).TakeString();

    public static unsafe void EventSetLogger(IntPtr handle, string value)
        => EventSetStringProperty(handle, value, &csharp_interop_event_set_logger);

    public static string? EventGetRelease(IntPtr handle) => csharp_interop_event_get_release(handle).TakeString();

    public static unsafe void EventSetRelease(IntPtr handle, string value)
        => EventSetStringProperty(handle, value, &csharp_interop_event_set_release);

    public static string? EventGetDist(IntPtr handle) => csharp_interop_event_get_dist(handle).TakeString();

    public static unsafe void EventSetDist(IntPtr handle, string value)
        => EventSetStringProperty(handle, value, &csharp_interop_event_set_dist);

    public static string? EventGetEnvironment(IntPtr handle)
        => csharp_interop_event_get_environment(handle).TakeString();

    public static unsafe void EventSetEnvironment(IntPtr handle, string value)
        => EventSetStringProperty(handle, value, &csharp_interop_event_set_environment);

    public static unsafe string? EventGetTag(IntPtr handle, string key)
    {
        fixed (char* keyPtr = key)
        {
            // Native returns an empty string for unset tags.
            var value = csharp_interop_event_get_tag(handle, keyPtr, key.Length).TakeString();
            return string.IsNullOrEmpty(value) ? null : value;
        }
    }

    public static unsafe void EventSetTag(IntPtr handle, string key, string value)
    {
        fixed (char* keyPtr = key)
        fixed (char* valuePtr = value)
        {
            csharp_interop_event_set_tag(handle, keyPtr, key.Length, valuePtr, value.Length);
        }
    }

    public static unsafe void EventRemoveTag(IntPtr handle, string key)
    {
        fixed (char* keyPtr = key)
        {
            csharp_interop_event_remove_tag(handle, keyPtr, key.Length);
        }
    }

    public static int EventGetExceptionCount(IntPtr handle) => csharp_interop_event_get_exception_count(handle);

    public static string? EventGetExceptionValue(IntPtr handle, int index)
    {
        var value = csharp_interop_event_get_exception_value(handle, index).TakeString();
        return string.IsNullOrEmpty(value) ? null : value;
    }

    public static unsafe void EventSetExceptionValue(IntPtr handle, int index, string value)
    {
        fixed (char* valuePtr = value)
        {
            csharp_interop_event_set_exception_value(handle, index, valuePtr, value.Length);
        }
    }
}
