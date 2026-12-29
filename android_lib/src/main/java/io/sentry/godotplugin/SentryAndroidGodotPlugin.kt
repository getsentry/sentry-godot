package io.sentry.godotplugin

import android.util.Log
import io.sentry.Attachment
import io.sentry.Baggage
import io.sentry.Breadcrumb
import io.sentry.Hint
import io.sentry.IScope
import io.sentry.IScopes
import io.sentry.ISerializer
import io.sentry.ISpan
import io.sentry.JsonUnknown
import io.sentry.NoOpLogger
import io.sentry.PropagationContext
import io.sentry.Scope
import io.sentry.ScopeType
import io.sentry.Scopes
import io.sentry.Sentry
import io.sentry.SentryAttributes
import io.sentry.SentryBaseEvent
import io.sentry.SentryEvent
import io.sentry.SentryLevel
import io.sentry.SentryLogEvent
import io.sentry.SentryLogEventAttributeValue
import io.sentry.SentryLogLevel
import io.sentry.SentryMetricsEvent
import io.sentry.SentryOptions
import io.sentry.SpanId
import io.sentry.TransactionContext
import io.sentry.TransactionOptions
import io.sentry.W3CTraceparentHeader
import io.sentry.android.core.SentryAndroid
import io.sentry.logger.ILoggerApi
import io.sentry.logger.SentryLogParameters
import io.sentry.metrics.IMetricsApi
import io.sentry.metrics.SentryMetricsParameters
import io.sentry.protocol.Feedback
import io.sentry.protocol.Message
import io.sentry.protocol.SentryException
import io.sentry.protocol.SentryId
import io.sentry.protocol.SentryStackFrame
import io.sentry.protocol.SentryStackTrace
import io.sentry.protocol.SentryThread
import io.sentry.protocol.SentryTransaction
import io.sentry.protocol.User
import io.sentry.util.TracingUtils
import java.io.File
import java.io.StringWriter
import kotlin.random.Random
import org.godotengine.godot.Dictionary
import org.godotengine.godot.Godot
import org.godotengine.godot.plugin.GodotPlugin
import org.godotengine.godot.plugin.UsedByGodot
import org.godotengine.godot.variant.Callable


@Suppress("unused")
class SentryAndroidGodotPlugin(godot: Godot) : GodotPlugin(godot) {
    companion object {
        private const val TAG = "sentry-godot"
    }

    private val eventsByHandle = object : ThreadLocal<MutableMap<Int, SentryBaseEvent>>() {
        override fun initialValue(): MutableMap<Int, SentryBaseEvent> {
            return mutableMapOf()
        }
    }

    private val breadcrumbsByHandle = object : ThreadLocal<MutableMap<Int, Breadcrumb>>() {
        override fun initialValue(): MutableMap<Int, Breadcrumb> {
            return mutableMapOf()
        }
    }

    private val logsByHandle = object : ThreadLocal<MutableMap<Int, SentryLogEvent>>() {
        override fun initialValue(): MutableMap<Int, SentryLogEvent> {
            return mutableMapOf()
        }
    }

    private val metricsByHandle = object : ThreadLocal<MutableMap<Int, SentryMetricsEvent>>() {
        override fun initialValue(): MutableMap<Int, SentryMetricsEvent> {
            return mutableMapOf()
        }
    }

    private val scopesByHandle = object : ThreadLocal<MutableMap<Int, IScope>>() {
        override fun initialValue(): MutableMap<Int, IScope> {
            return mutableMapOf()
        }
    }

    private val combinedScopesByHandle = object : ThreadLocal<MutableMap<Int, IScopes>>() {
        override fun initialValue(): MutableMap<Int, IScopes> {
            return mutableMapOf()
        }
    }

    // Thread-local is safe here: the C++ layer thread-guards every span method, so a span is only
    // ever touched from the thread that started it.
    private val spansByHandle = object : ThreadLocal<MutableMap<Int, ISpan>>() {
        override fun initialValue(): MutableMap<Int, ISpan> {
            return mutableMapOf()
        }
    }

    private fun getBaseEvent(eventHandle: Int): SentryBaseEvent? {
        // Accessors that are supported in transactions use this call.
        // SentryTransaction is a sibling class of SentryEvent and does not expose message, level,
        // logger, fingerprint, crash state, threads, exceptions, or a writable timestamp.
        // Fingerprints affect error issue grouping and do not control transaction grouping.
        val event: SentryBaseEvent? = eventsByHandle.get()?.get(eventHandle)
        if (event == null) {
            Log.e(TAG, "Internal Error -- SentryBaseEvent not found: $eventHandle")
        }
        return event
    }

    private fun getEvent(eventHandle: Int): SentryEvent? {
        return getBaseEvent(eventHandle) as? SentryEvent
    }

    private fun getBreadcrumb(breadcrumbHandle: Int): Breadcrumb? {
        val crumb: Breadcrumb? = breadcrumbsByHandle.get()?.get(breadcrumbHandle)
        if (crumb == null) {
            Log.e(TAG, "Internal Error -- Breadcrumb not found: $breadcrumbHandle")
        }
        return crumb
    }

    private fun getLog(logHandle: Int): SentryLogEvent? {
        val logEvent: SentryLogEvent? = logsByHandle.get()?.get(logHandle)
        if (logEvent == null) {
            Log.e(TAG, "Internal Error -- SentryLogEvent not found: $logHandle")
        }
        return logEvent
    }

    private fun getMetric(metricHandle: Int): SentryMetricsEvent? {
        val metricEvent: SentryMetricsEvent? = metricsByHandle.get()?.get(metricHandle)
        if (metricEvent == null) {
            Log.e(TAG, "Internal Error -- SentryMetricsEvent not found: $metricHandle")
        }
        return metricEvent
    }

    private fun getScope(scopeHandle: Int): IScope? {
        val scope: IScope? = scopesByHandle.get()?.get(scopeHandle)
        if (scope == null) {
            Log.e(TAG, "Internal Error -- Scope not found: $scopeHandle")
        }
        return scope
    }

    private fun getSpan(spanHandle: Int): ISpan? {
        val span: ISpan? = spansByHandle.get()?.get(spanHandle)
        if (span == null) {
            Log.e(TAG, "Internal Error -- Span not found: $spanHandle")
        }
        return span
    }

    // Returns combined scopes by the given scope handle (scope is owned by C++ layer).
    // This layers the current scope over the global and isolation scopes, so scope data applies per capture.
    // The trace is not layered: sentry-java resolves the propagation context through defaultScopeType, which we pin
    // to GLOBAL, so captures stay on the trace setTrace wrote there and a blank local scope never forks it.
    private fun combinedScopes(scopeHandle: Int): IScopes? {
        if (!Sentry.isEnabled()) {
            return null
        }
        val local = getScope(scopeHandle) ?: return null
        val cache = combinedScopesByHandle.get()
        cache?.get(scopeHandle)?.let { return it }
        val scopes = Sentry.getCurrentScopes()
        val combined =
            Scopes(local, scopes.isolationScope, scopes.globalScope, "SentryAndroidGodotPlugin.combinedScopes")
        cache?.put(scopeHandle, combined)
        return combined
    }

    private fun scopedMetrics(scopeHandle: Int): IMetricsApi {
        return combinedScopes(scopeHandle)?.metrics() ?: Sentry.metrics()
    }

    private fun scopedLogger(scopeHandle: Int): ILoggerApi {
        return combinedScopes(scopeHandle)?.logger() ?: Sentry.logger()
    }

    private fun registerEvent(event: SentryBaseEvent): Int {
        val eventsMap = eventsByHandle.get() ?: run {
            Log.e(TAG, "Internal Error -- eventsByHandle is null")
            return 0
        }

        var handle = Random.nextInt()
        while (eventsMap.containsKey(handle)) {
            handle = Random.nextInt()
        }

        eventsMap[handle] = event
        return handle
    }

    private fun registerBreadcrumb(crumb: Breadcrumb): Int {
        val breadcrumbsMap = breadcrumbsByHandle.get() ?: run {
            Log.e(TAG, "Internal Error -- breadcrumbsByHandle is null")
            return 0
        }

        var handle = Random.nextInt()
        while (breadcrumbsMap.containsKey(handle)) {
            handle = Random.nextInt()
        }

        breadcrumbsMap[handle] = crumb
        return handle
    }

    private fun registerLog(logEvent: SentryLogEvent): Int {
        val logsMap = logsByHandle.get() ?: run {
            Log.e(TAG, "Internal Error -- logsMap is null")
            return 0
        }

        var handle = Random.nextInt()
        while (logsMap.containsKey(handle)) {
            handle = Random.nextInt()
        }

        logsMap[handle] = logEvent
        return handle
    }

    private fun registerMetric(metricEvent: SentryMetricsEvent): Int {
        val metricsMap = metricsByHandle.get() ?: run {
            Log.e(TAG, "Internal Error -- metricsMap is null")
            return 0
        }

        var handle = Random.nextInt()
        while (metricsMap.containsKey(handle)) {
            handle = Random.nextInt()
        }

        metricsMap[handle] = metricEvent
        return handle
    }

    private fun registerScope(scope: IScope): Int {
        val scopesMap = scopesByHandle.get() ?: run {
            Log.e(TAG, "Internal Error -- scopesByHandle is null")
            return 0
        }

        var handle = Random.nextInt()
        while (handle == 0 || scopesMap.containsKey(handle)) {
            handle = Random.nextInt()
        }

        scopesMap[handle] = scope
        return handle
    }

    private fun registerSpan(span: ISpan): Int {
        if (span.isNoOp) {
            return 0
        }

        val spansMap = spansByHandle.get() ?: run {
            Log.e(TAG, "Internal Error -- spansByHandle is null")
            return 0
        }

        var handle = Random.nextInt()
        while (handle == 0 || spansMap.containsKey(handle)) {
            handle = Random.nextInt()
        }

        spansMap[handle] = span
        return handle
    }

    override fun getPluginName(): String {
        return "SentryAndroidGodotPlugin"
    }

    @UsedByGodot
    fun init(
        optionsData: Dictionary,
        beforeSendHandlerId: Long,
        beforeSendTransactionHandlerId: Long,
        beforeSendFeedbackHandlerId: Long,
        beforeSendLogHandlerId: Long,
        beforeSendMetricHandlerId: Long
    ) {
        Log.v(TAG, "Initializing Sentry Android")

        try {
            val dsn = optionsData["dsn"] as String
            val debug = optionsData["debug"] as Boolean
            val release = optionsData["release"] as String
            val dist = optionsData["dist"] as String
            val environment = optionsData["environment"] as String
            val sampleRate = optionsData["sample_rate"].toDoubleOrThrow()
            val tracesSampleRate = optionsData["traces_sample_rate"].toDoubleOrThrow()
            val tracePropagationTargets = (optionsData["trace_propagation_targets"] as Array<*>).map { it as String }
            val propagateTraceparent = optionsData["propagate_traceparent"] as Boolean
            val orgId = optionsData["org_id"] as String
            val maxBreadcrumbs = optionsData["max_breadcrumbs"].toIntOrThrow()
            val autoSessionTracking = optionsData["auto_session_tracking"] as Boolean
            val sessionTrackingIntervalMs = optionsData["session_tracking_interval_ms"].toLongOrThrow()
            val enableAnrDetection = optionsData["enable_anr_detection"] as Boolean
            val anrTimeoutIntervalMs = optionsData["anr_timeout_interval_ms"].toLongOrThrow()
            val attachAnrThreadDump = optionsData["attach_anr_thread_dump"] as Boolean
            val shutdownTimeoutMs = optionsData["shutdown_timeout_ms"].toLongOrThrow()
            val replaySessionSampleRate = optionsData["replay_session_sample_rate"].toDoubleOrThrow()
            val replayOnErrorSampleRate = optionsData["replay_on_error_sample_rate"].toDoubleOrThrow()
            val replayQuality = optionsData["replay_quality"].toIntOrThrow().toSentryReplayQuality()

            SentryAndroid.init(godot.getActivity()!!.applicationContext) { options ->
                options.dsn = dsn.ifEmpty { null }
                options.isDebug = debug
                options.release = release.ifEmpty { null }
                options.dist = dist.ifEmpty { null }
                options.environment = environment.ifEmpty { null }
                options.sampleRate = sampleRate
                options.tracesSampleRate = tracesSampleRate
                options.setTracePropagationTargets(tracePropagationTargets)
                options.isPropagateTraceparent = propagateTraceparent
                options.orgId = orgId.ifEmpty { null }
                options.maxBreadcrumbs = maxBreadcrumbs
                options.isEnableAutoSessionTracking = autoSessionTracking
                options.sessionTrackingIntervalMillis = sessionTrackingIntervalMs
                options.sdkVersion?.name = "sentry.java.android.godot"
                options.nativeSdkName = "sentry.native.android.godot"
                options.isAnrEnabled = enableAnrDetection
                options.anrTimeoutIntervalMillis = anrTimeoutIntervalMs
                options.isAttachAnrThreadDump = attachAnrThreadDump
                options.shutdownTimeoutMillis = shutdownTimeoutMs
                options.isTombstoneEnabled = true
                // Android top-level API writes to current scope by default.
                // Re-route it to global scope so Sentry.setTag/setUser/addBreadcrumb and the automatic integration
                // breadcrumbs land on the process-wide, native-synced global scope. Our layer owns the current slot for
                // local (with_scope) data, and captures merge global + local.
                options.defaultScopeType = ScopeType.GLOBAL
                options.sessionReplay.sessionSampleRate = replaySessionSampleRate
                options.sessionReplay.onErrorSampleRate = replayOnErrorSampleRate
                options.sessionReplay.quality = replayQuality
                options.sessionReplay.isCaptureSurfaceViews = true
                options.beforeSend =
                    SentryOptions.BeforeSendCallback { event: SentryEvent, hint: Hint ->
                        Log.v(TAG, "beforeSend: ${event.eventId} isCrashed: ${event.isCrashed}")
                        val handle: Int = registerEvent(event)
                        Callable.call(beforeSendHandlerId, "before_send", handle)
                        eventsByHandle.get()?.remove(handle) as? SentryEvent
                    }
                options.beforeSendTransaction =
                    SentryOptions.BeforeSendTransactionCallback { transaction: SentryTransaction, hint: Hint ->
                        val handle: Int = registerEvent(transaction)
                        Callable.call(beforeSendTransactionHandlerId, "before_send_transaction", handle)
                        eventsByHandle.get()?.remove(handle) as? SentryTransaction
                    }
                options.beforeSendFeedback =
                    SentryOptions.BeforeSendCallback { event: SentryEvent, hint: Hint ->
                        val handle: Int = registerEvent(event)
                        Callable.call(beforeSendFeedbackHandlerId, "before_send_feedback", handle)
                        eventsByHandle.get()?.remove(handle) as? SentryEvent
                    }
                if (beforeSendLogHandlerId != 0L) {
                    options.logs.beforeSend =
                        SentryOptions.Logs.BeforeSendLogCallback { logEvent ->
                            val handle: Int = registerLog(logEvent)
                            Callable.call(beforeSendLogHandlerId, "before_send_log", handle)
                            logsByHandle.get()?.remove(handle) // Returns the log or null if it was discarded.
                        }
                }
                if (beforeSendMetricHandlerId != 0L) {
                    options.metrics.beforeSend =
                        SentryOptions.Metrics.BeforeSendMetricCallback { metricEvent, hint ->
                            val handle: Int = registerMetric(metricEvent)
                            Callable.call(beforeSendMetricHandlerId, "before_send_metric", handle)
                            metricsByHandle.get()?.remove(handle) // Returns the metric or null if it was discarded.
                        }
                }
            }
        } catch (e: Exception) {
            Log.e(TAG, "Error initializing Sentry for Android", e)
            return
        }
    }

    @UsedByGodot
    fun startSession() {
        Sentry.startSession()
    }

    @UsedByGodot
    fun endSession() {
        Sentry.endSession()
    }

    @UsedByGodot
    fun close() {
        Sentry.close()
    }

    @UsedByGodot
    fun isEnabled(): Boolean {
        return Sentry.isEnabled()
    }

    @UsedByGodot
    fun addFileAttachment(path: String, filename: String, contentType: String, attachmentType: String) {
        val attachment = Attachment(
            path,
            filename.ifEmpty { File(path).name },
            contentType.ifEmpty { null },
            attachmentType.ifEmpty { null },
            false
        )
        Sentry.getGlobalScope().addAttachment(attachment)
    }

    @UsedByGodot
    fun addBytesAttachment(bytes: ByteArray, filename: String, contentType: String, attachmentType: String) {
        val attachment = Attachment(
            bytes,
            filename,
            contentType.ifEmpty { null },
            attachmentType.ifEmpty { null },
            false
        )
        Sentry.getGlobalScope().addAttachment(attachment)
    }

    @UsedByGodot
    fun clearAttachments() {
        Sentry.getGlobalScope().clearAttachments()
    }

    @UsedByGodot
    fun setContext(key: String, value: Dictionary) {
        Sentry.getGlobalScope().setContexts(key, value)
    }

    @UsedByGodot
    fun removeContext(key: String) {
        Sentry.getGlobalScope().removeContexts(key)
    }

    @UsedByGodot
    fun setTag(key: String, value: String) {
        Sentry.setTag(key, value)
    }

    @UsedByGodot
    fun removeTag(key: String) {
        Sentry.removeTag(key)
    }

    @UsedByGodot
    fun setUser(id: String, userName: String, email: String, ipAddress: String) {
        val user = User()
        if (id.isNotEmpty()) {
            user.id = id
        }
        if (userName.isNotEmpty()) {
            user.username = userName
        }
        if (email.isNotEmpty()) {
            user.email = email
        }
        if (ipAddress.isNotEmpty()) {
            user.ipAddress = ipAddress
        }
        Sentry.setUser(user)
    }

    @UsedByGodot
    fun removeUser() {
        Sentry.setUser(null)
    }

    @UsedByGodot
    fun addBreadcrumb(handle: Int) {
        val crumb = getBreadcrumb(handle) ?: return
        Sentry.addBreadcrumb(crumb)
    }

    @UsedByGodot
    fun log(scopeHandle: Int, level: Int, body: String, attributes: Dictionary) {
        val logger = scopedLogger(scopeHandle)
        if (attributes.isEmpty()) {
            logger.log(level.toSentryLogLevel(), body)
        } else {
            val sentryAttributes = SentryAttributes.fromMap(attributes)
            logger.log(
                level.toSentryLogLevel(),
                SentryLogParameters.create(sentryAttributes),
                body
            )
        }
    }

    @UsedByGodot
    fun metricsAddCount(scopeHandle: Int, name: String, value: Long, attributes: Dictionary) {
        val metrics = scopedMetrics(scopeHandle)
        if (attributes.isEmpty()) {
            metrics.count(name, value.toDouble())
        } else {
            val sentryAttributes = SentryAttributes.fromMap(attributes)
            metrics.count(name, value.toDouble(), null, SentryMetricsParameters.create(sentryAttributes))
        }
    }

    @UsedByGodot
    fun metricsAddGauge(scopeHandle: Int, name: String, value: Double, unit: String, attributes: Dictionary) {
        val metrics = scopedMetrics(scopeHandle)
        if (attributes.isEmpty()) {
            metrics.gauge(name, value, unit.ifEmpty { null })
        } else {
            val sentryAttributes = SentryAttributes.fromMap(attributes)
            metrics.gauge(name, value, unit.ifEmpty { null }, SentryMetricsParameters.create(sentryAttributes))
        }
    }

    @UsedByGodot
    fun metricsAddDistribution(scopeHandle: Int, name: String, value: Double, unit: String, attributes: Dictionary) {
        val metrics = scopedMetrics(scopeHandle)
        if (attributes.isEmpty()) {
            metrics.distribution(name, value, unit.ifEmpty { null })
        } else {
            val sentryAttributes = SentryAttributes.fromMap(attributes)
            metrics.distribution(name, value, unit.ifEmpty { null }, SentryMetricsParameters.create(sentryAttributes))
        }
    }

    @UsedByGodot
    fun setAttributeBool(name: String, value: Boolean) {
        Sentry.setAttribute(name, value)
    }

    @UsedByGodot
    fun setAttributeLong(name: String, value: Long) {
        Sentry.setAttribute(name, value)
    }

    @UsedByGodot
    fun setAttributeDouble(name: String, value: Double) {
        Sentry.setAttribute(name, value)
    }

    @UsedByGodot
    fun setAttributeString(name: String, value: String) {
        Sentry.setAttribute(name, value)
    }

    @UsedByGodot
    fun removeAttribute(name: String) {
        Sentry.removeAttribute(name)
    }

    @UsedByGodot
    fun getLastEventId(): String {
        return Sentry.getLastEventId().toString()
    }

    @UsedByGodot
    fun setTrace(traceId: String, parentSpanId: String) {
        TracingUtils.setTrace(
            Sentry.getCurrentScopes(),
            PropagationContext(
                SentryId(traceId),
                SpanId(),
                if (parentSpanId.isEmpty()) null else SpanId(parentSpanId),
                null,
                null,
            ),
        )
    }

    @UsedByGodot
    fun createEvent(): Int {
        val event = SentryEvent()
        val handle = registerEvent(event)
        return handle
    }

    @UsedByGodot
    fun releaseEvent(eventHandle: Int) {
        val eventsMap = eventsByHandle.get() ?: run {
            Log.e(TAG, "Internal Error -- eventsByHandle is null")
            return
        }

        eventsMap.remove(eventHandle)
    }

    @UsedByGodot
    fun captureEvent(scopeHandle: Int, eventHandle: Int): String {
        val event: SentryEvent = getEvent(eventHandle) ?: run {
            Log.e(TAG, "Failed to capture event: $eventHandle")
            return ""
        }
        val scopes = combinedScopes(scopeHandle)
        val id = scopes?.captureEvent(event) ?: Sentry.captureEvent(event)
        return id.toString()
    }

    @UsedByGodot
    fun captureFeedback(
        scopeHandle: Int,
        message: String,
        contactEmail: String,
        name: String,
        associatedEventId: String
    ) {
        val feedback = Feedback(message)
        feedback.contactEmail = contactEmail.ifEmpty { null }
        feedback.name = name.ifEmpty { null }
        if (associatedEventId.isNotEmpty()) {
            feedback.setAssociatedEventId(SentryId(associatedEventId))
        }
        val feedbackApi = combinedScopes(scopeHandle)?.feedback() ?: Sentry.feedback()
        feedbackApi.capture(feedback)
    }

    @UsedByGodot
    fun eventGetId(eventHandle: Int): String {
        val id = getBaseEvent(eventHandle)?.eventId ?: return ""
        return id.toString()
    }

    @UsedByGodot
    fun eventSetMessage(eventHandle: Int, message: String) {
        val event: SentryEvent = getEvent(eventHandle) ?: return
        val sentryMessage = Message()
        sentryMessage.formatted = message
        event.message = sentryMessage
    }

    @UsedByGodot
    fun eventGetMessage(eventHandle: Int): String {
        return getEvent(eventHandle)?.message?.formatted ?: ""
    }

    @UsedByGodot
    fun eventSetTimestamp(eventHandle: Int, microsSinceUnixEpoch: Long) {
        val event: SentryEvent = getEvent(eventHandle) ?: return
        event.timestamp = microsSinceUnixEpoch.microsecondsToTimestamp()
    }

    @UsedByGodot
    fun eventGetTimestamp(eventHandle: Int): Long {
        val event: SentryEvent = getEvent(eventHandle) ?: return 0
        return event.timestamp?.toMicros() ?: 0
    }

    @UsedByGodot
    fun eventGetPlatform(eventHandle: Int): String {
        return getBaseEvent(eventHandle)?.platform ?: ""
    }

    @UsedByGodot
    fun eventSetLevel(eventHandle: Int, level: Int) {
        getEvent(eventHandle)?.level = level.toSentryLevel()
    }

    @UsedByGodot
    fun eventGetLevel(eventHandle: Int): Int {
        return getEvent(eventHandle)?.level?.toInt() ?: SentryLevel.ERROR.toInt()
    }

    @UsedByGodot
    fun eventSetLogger(eventHandle: Int, logger: String) {
        getEvent(eventHandle)?.logger = logger
    }

    @UsedByGodot
    fun eventGetLogger(eventHandle: Int): String {
        return getEvent(eventHandle)?.logger ?: ""
    }

    @UsedByGodot
    fun eventSetRelease(eventHandle: Int, release: String) {
        getBaseEvent(eventHandle)?.release = release
    }

    @UsedByGodot
    fun eventGetRelease(eventHandle: Int): String {
        return getBaseEvent(eventHandle)?.release ?: ""
    }

    @UsedByGodot
    fun eventSetDist(eventHandle: Int, dist: String) {
        getBaseEvent(eventHandle)?.dist = dist
    }

    @UsedByGodot
    fun eventGetDist(eventHandle: Int): String {
        return getBaseEvent(eventHandle)?.dist ?: ""
    }

    @UsedByGodot
    fun eventSetEnvironment(eventHandle: Int, environment: String) {
        getBaseEvent(eventHandle)?.environment = environment
    }

    @UsedByGodot
    fun eventGetEnvironment(eventHandle: Int): String {
        return getBaseEvent(eventHandle)?.environment ?: ""
    }

    @UsedByGodot
    fun eventSetTag(eventHandle: Int, key: String, value: String) {
        getBaseEvent(eventHandle)?.setTag(key, value)
    }

    @UsedByGodot
    fun eventGetTag(eventHandle: Int, key: String): String {
        return getBaseEvent(eventHandle)?.getTag(key) ?: ""
    }

    @UsedByGodot
    fun eventRemoveTag(eventHandle: Int, key: String) {
        getBaseEvent(eventHandle)?.removeTag(key)
    }

    @UsedByGodot
    fun eventSetExtra(eventHandle: Int, key: String, wrapper: Dictionary) {
        getBaseEvent(eventHandle)?.setExtra(key, wrapper["value"])
    }

    @UsedByGodot
    fun eventRemoveExtra(eventHandle: Int, key: String) {
        getBaseEvent(eventHandle)?.removeExtra(key)
    }

    @UsedByGodot
    fun eventSetUser(eventHandle: Int, id: String, userName: String, email: String, ipAddress: String) {
        val event = getBaseEvent(eventHandle) ?: return
        val user = User()
        if (id.isNotEmpty()) {
            user.id = id
        }
        if (userName.isNotEmpty()) {
            user.username = userName
        }
        if (email.isNotEmpty()) {
            user.email = email
        }
        if (ipAddress.isNotEmpty()) {
            user.ipAddress = ipAddress
        }
        event.user = user
    }

    @UsedByGodot
    fun eventRemoveUser(eventHandle: Int) {
        getBaseEvent(eventHandle)?.user = null
    }

    @UsedByGodot
    fun eventSetFingerprint(eventHandle: Int, fingerprint: Array<String>) {
        val event = getEvent(eventHandle) ?: return
        event.fingerprints = if (fingerprint.isEmpty()) null else fingerprint.toList()
    }

    @UsedByGodot
    fun eventSetContext(eventHandle: Int, key: String, value: Dictionary) {
        val event = getBaseEvent(eventHandle) ?: return
        event.contexts[key] = value
    }

    @UsedByGodot
    fun eventMergeContext(eventHandle: Int, key: String, value: Dictionary) {
        val event = getBaseEvent(eventHandle) ?: return

        val existingContext: Any? = event.contexts[key]

        if (existingContext is Dictionary) {
            // Fast path: merge Dictionary directly.
            existingContext.putAll(value)
        } else if (existingContext is JsonUnknown) {
            // Typed protocol object (Device, OperatingSystem, etc.).
            val unknown = existingContext.unknown?.toMutableMap() ?: mutableMapOf()
            for ((k, v) in value) {
                unknown[k] = v
            }
            existingContext.unknown = unknown
        } else {
            val existingMap = existingContext as? Map<*, *>
            existingMap?.let {
                // Merge elements from existing context into new context, but only for keys
                // that don't already exist in the new context.
                for ((k, v) in it) {
                    val kStr: String = k as? String ?: continue
                    if (!value.containsKey(kStr)) {
                        value[kStr] = v
                    }
                }
            }
            event.contexts[key] = value
        }
    }

    @UsedByGodot
    fun eventIsCrash(eventHandle: Int): Boolean {
        return getEvent(eventHandle)?.isCrashed == true
    }

    @UsedByGodot
    fun eventToJson(eventHandle: Int): String {
        val event = getBaseEvent(eventHandle) ?: return ""
        val serializer: ISerializer = Sentry.getCurrentScopes().options.serializer
        val writer = StringWriter()
        serializer.serialize(event, writer)
        return writer.toString()
    }

    @UsedByGodot
    fun eventAddThreadStackTrace(eventHandle: Int, threadData: Dictionary) {
        val event = getEvent(eventHandle) ?: return

        val stackTrace = SentryStackTrace()
        stackTrace.frames = mutableListOf()

        val framesData = threadData["frames"] as Array<*>

        for (el in framesData) {
            val frameData = el as Dictionary
            val frame = SentryStackFrame().apply {
                filename = frameData["filename"] as? String
                function = frameData["function"] as? String
                lineno = frameData["lineno"].toIntOrNull()
                isInApp = frameData["in_app"] as? Boolean
                platform = frameData["platform"] as? String

                if (frameData.containsKey("context_line")) {
                    contextLine = frameData["context_line"] as? String
                    preContext = (frameData["pre_context"] as? Array<*>)?.map { it as String }
                    postContext = (frameData["post_context"] as? Array<*>)?.map { it as String }
                }

                if (frameData.containsKey("vars")) {
                    vars = frameData["vars"] as? Dictionary
                }
            }

            stackTrace.frames?.add(frame)
        }

        val thread = SentryThread()
        thread.stacktrace = stackTrace
        thread.id = threadData["thread_id"].toLongOrNull()
        thread.isMain = threadData["main"] as? Boolean
        thread.isCrashed = threadData["crashed"] as? Boolean
        thread.isCurrent = threadData["current"] as? Boolean

        if (event.threads == null) {
            event.threads = mutableListOf()
        }
        event.threads?.add(thread)
    }

    @UsedByGodot
    fun eventAddException(eventHandle: Int, type: String, value: String, threadId: Long) {
        val event = getEvent(eventHandle) ?: return

        val exception = SentryException()
        exception.type = type
        exception.value = value
        exception.threadId = threadId

        if (event.exceptions == null) {
            event.exceptions = mutableListOf()
        }
        event.exceptions?.add(exception)
    }

    @UsedByGodot
    fun eventGetExceptionCount(eventHandle: Int): Int {
        return getEvent(eventHandle)?.exceptions?.size ?: 0
    }

    @UsedByGodot
    fun eventSetExceptionValue(eventHandle: Int, index: Int, value: String) {
        getEvent(eventHandle)?.exceptions?.getOrNull(index)?.value = value
    }

    @UsedByGodot
    fun eventGetExceptionValue(eventHandle: Int, index: Int): String {
        return getEvent(eventHandle)?.exceptions?.getOrNull(index)?.value ?: ""
    }

    @UsedByGodot
    fun createBreadcrumb(): Int {
        val crumb = Breadcrumb()
        val handle = registerBreadcrumb(crumb)
        return handle
    }

    @UsedByGodot
    fun releaseBreadcrumb(handle: Int) {
        val breadcrumbsMap = breadcrumbsByHandle.get() ?: run {
            Log.e(TAG, "Internal Error -- breadcrumbsByHandle is null")
            return
        }

        breadcrumbsMap.remove(handle)
    }

    @UsedByGodot
    fun breadcrumbSetMessage(handle: Int, message: String) {
        getBreadcrumb(handle)?.message = message
    }

    @UsedByGodot
    fun breadcrumbGetMessage(handle: Int): String {
        return getBreadcrumb(handle)?.message ?: ""
    }

    @UsedByGodot
    fun breadcrumbSetCategory(handle: Int, category: String) {
        getBreadcrumb(handle)?.category = category
    }

    @UsedByGodot
    fun breadcrumbGetCategory(handle: Int): String {
        return getBreadcrumb(handle)?.category ?: ""
    }

    @UsedByGodot
    fun breadcrumbSetLevel(handle: Int, level: Int) {
        getBreadcrumb(handle)?.level = level.toSentryLevel()
    }

    @UsedByGodot
    fun breadcrumbGetLevel(handle: Int): Int {
        return getBreadcrumb(handle)?.level?.toInt() ?: SentryLevel.INFO.toInt()
    }

    @UsedByGodot
    fun breadcrumbSetType(handle: Int, type: String) {
        getBreadcrumb(handle)?.type = type
    }

    @UsedByGodot
    fun breadcrumbGetType(handle: Int): String {
        return getBreadcrumb(handle)?.type ?: ""
    }

    @UsedByGodot
    fun breadcrumbSetData(handle: Int, data: Dictionary) {
        val crumb = getBreadcrumb(handle) ?: return

        crumb.data.clear()

        for ((k, v) in data) {
            crumb.data[k] = v
        }
    }

    @UsedByGodot
    fun breadcrumbGetTimestamp(handle: Int): Long {
        val crumb = getBreadcrumb(handle) ?: return 0
        return crumb.timestamp.toMicros()
    }

    @UsedByGodot
    fun createScope(): Int {
        return registerScope(Scope(Sentry.getCurrentScopes().options))
    }

    @UsedByGodot
    fun cloneScope(handle: Int): Int {
        val scope = getScope(handle) ?: return 0
        return registerScope(scope.clone())
    }

    @UsedByGodot
    fun releaseScope(handle: Int) {
        scopesByHandle.get()?.remove(handle)
        combinedScopesByHandle.get()?.remove(handle)
    }

    @UsedByGodot
    fun scopeSetContext(handle: Int, key: String, value: Dictionary) {
        getScope(handle)?.setContexts(key, value)
    }

    @UsedByGodot
    fun scopeSetTag(handle: Int, key: String, value: String) {
        getScope(handle)?.setTag(key, value)
    }

    @UsedByGodot
    fun scopeSetUser(handle: Int, id: String, userName: String, email: String, ipAddress: String) {
        val scope = getScope(handle) ?: return
        val user = User()
        if (id.isNotEmpty()) {
            user.id = id
        }
        if (userName.isNotEmpty()) {
            user.username = userName
        }
        if (email.isNotEmpty()) {
            user.email = email
        }
        if (ipAddress.isNotEmpty()) {
            user.ipAddress = ipAddress
        }
        scope.user = user
    }

    @UsedByGodot
    fun scopeRemoveUser(handle: Int) {
        getScope(handle)?.user = null
    }

    @UsedByGodot
    fun scopeSetLevel(handle: Int, level: Int) {
        getScope(handle)?.level = level.toSentryLevel()
    }

    @UsedByGodot
    fun scopeSetFingerprint(handle: Int, fingerprint: Array<String>) {
        getScope(handle)?.fingerprint = fingerprint.toList()
    }

    @UsedByGodot
    fun scopeSetAttributeBool(handle: Int, name: String, value: Boolean) {
        getScope(handle)?.setAttribute(name, value)
    }

    @UsedByGodot
    fun scopeSetAttributeLong(handle: Int, name: String, value: Long) {
        getScope(handle)?.setAttribute(name, value)
    }

    @UsedByGodot
    fun scopeSetAttributeDouble(handle: Int, name: String, value: Double) {
        getScope(handle)?.setAttribute(name, value)
    }

    @UsedByGodot
    fun scopeSetAttributeString(handle: Int, name: String, value: String) {
        getScope(handle)?.setAttribute(name, value)
    }

    @UsedByGodot
    fun scopeAddBreadcrumb(scopeHandle: Int, crumbHandle: Int) {
        val scope = getScope(scopeHandle) ?: return
        val crumb = getBreadcrumb(crumbHandle) ?: return
        scope.addBreadcrumb(crumb)
    }

    @UsedByGodot
    fun scopeAddFileAttachment(
        handle: Int,
        path: String,
        filename: String,
        contentType: String,
        attachmentType: String
    ) {
        val scope = getScope(handle) ?: return
        scope.addAttachment(
            Attachment(
                path,
                filename.ifEmpty { File(path).name },
                contentType.ifEmpty { null },
                attachmentType.ifEmpty { null },
                false
            )
        )
    }

    @UsedByGodot
    fun scopeAddBytesAttachment(
        handle: Int,
        bytes: ByteArray,
        filename: String,
        contentType: String,
        attachmentType: String
    ) {
        val scope = getScope(handle) ?: return
        scope.addAttachment(
            Attachment(
                bytes,
                filename,
                contentType.ifEmpty { null },
                attachmentType.ifEmpty { null },
                false
            )
        )
    }

    @UsedByGodot
    fun scopeClear(handle: Int) {
        val scope = getScope(handle) ?: return
        scope.clear()
        // WORKAROUND: Scope.clear() only clears transaction, leaving the active span in place.
        scope.setActiveSpan(null)
    }

    @UsedByGodot
    fun scopeSetSpan(scopeHandle: Int, spanHandle: Int) {
        val scope = getScope(scopeHandle) ?: return
        scope.setActiveSpan(if (spanHandle != 0) getSpan(spanHandle) else null)
    }

    @UsedByGodot
    fun startSpan(name: String, op: String): Int {
        if (!Sentry.isEnabled()) {
            return 0
        }

        // Keep this transaction on the same trace as captures made outside it.
        val propagationContext = Sentry.getCurrentScopes().globalScope.propagationContext
        val baggage = Baggage(NoOpLogger.getInstance()).apply { sampleRand = propagationContext.sampleRand }
        val context = TransactionContext(
            propagationContext.traceId,
            SpanId(),
            propagationContext.parentSpanId,
            null,
            baggage
        )
        context.name = name
        context.operation = op

        return registerSpan(Sentry.startTransaction(context, TransactionOptions()))
    }

    @UsedByGodot
    fun spanStartChild(handle: Int, name: String, op: String): Int {
        val span = getSpan(handle) ?: return 0
        return registerSpan(span.startChild(op, name))
    }

    @UsedByGodot
    fun spanSetAttributeBool(handle: Int, key: String, value: Boolean) {
        getSpan(handle)?.setData(key, value)
    }

    @UsedByGodot
    fun spanSetAttributeLong(handle: Int, key: String, value: Long) {
        getSpan(handle)?.setData(key, value)
    }

    @UsedByGodot
    fun spanSetAttributeDouble(handle: Int, key: String, value: Double) {
        getSpan(handle)?.setData(key, value)
    }

    @UsedByGodot
    fun spanSetAttributeString(handle: Int, key: String, value: String) {
        getSpan(handle)?.setData(key, value)
    }

    @UsedByGodot
    fun spanSetStatus(handle: Int, status: Int) {
        getSpan(handle)?.status = status.toSentrySpanStatus()
    }

    @UsedByGodot
    fun spanEnd(handle: Int) {
        getSpan(handle)?.finish()
    }

    @UsedByGodot
    fun spanGetTraceHeaders(handle: Int): Array<String> {
        val span = getSpan(handle) ?: return emptyArray()
        val headers = mutableListOf<String>()
        span.toSentryTrace().let { headers.add("${it.name}: ${it.value}") }
        span.toBaggageHeader(null)?.let { headers.add("${it.name}: ${it.value}") }
        if (Sentry.getCurrentScopes().options.isPropagateTraceparent) {
            val context = span.spanContext
            W3CTraceparentHeader(context.traceId, context.spanId, span.isSampled ?: false).let {
                headers.add("${it.name}: ${it.value}")
            }
        }
        return headers.toTypedArray()
    }

    @UsedByGodot
    fun releaseSpan(handle: Int) {
        spansByHandle.get()?.remove(handle)
    }

    @UsedByGodot
    fun releaseLog(handle: Int) {
        val logsMap = logsByHandle.get() ?: run {
            Log.e(TAG, "Internal Error -- logsByHandle is null")
            return
        }

        logsMap.remove(handle)
    }

    @UsedByGodot
    fun logSetLevel(handle: Int, level: Int) {
        getLog(handle)?.level = level.toSentryLogLevel()
    }

    @UsedByGodot
    fun logGetLevel(handle: Int): Int {
        return getLog(handle)?.level?.toInt() ?: SentryLogLevel.INFO.toInt()
    }

    @UsedByGodot
    fun logSetBody(handle: Int, body: String) {
        getLog(handle)?.body = body
    }

    @UsedByGodot
    fun logGetBody(handle: Int): String {
        return getLog(handle)?.body ?: ""
    }

    @UsedByGodot
    fun logGetAttribute(handle: Int, name: String): Dictionary {
        // NOTE: Use Dictionary container for the value to avoid object wrapper creation.
        val attr = getLog(handle)?.attributes?.get(name) ?: return Dictionary()
        val result = Dictionary()
        result["type"] = attr.type
        result["value"] = attr.value
        return result
    }

    @UsedByGodot
    fun logSetAttribute(handle: Int, attributeData: Dictionary) {
        val log = getLog(handle) ?: return
        val name = attributeData["name"] as String
        val type = attributeData["type"] as String
        val value = attributeData["value"]
        val logAttributes =
            log.attributes ?: HashMap<String, SentryLogEventAttributeValue>().also { log.attributes = it }
        logAttributes[name] = SentryLogEventAttributeValue(type, value)
    }

    @UsedByGodot
    fun logAddAttributes(handle: Int, attributes: Dictionary) {
        val log = getLog(handle) ?: return
        val logAttributes =
            log.attributes ?: HashMap<String, SentryLogEventAttributeValue>().also { log.attributes = it }
        for ((key, value) in attributes) {
            val attrValue = when (value) {
                is Boolean -> SentryLogEventAttributeValue("boolean", value)
                is Int, is Long -> SentryLogEventAttributeValue("integer", value)
                is Float, is Double -> SentryLogEventAttributeValue("double", value)
                is String -> SentryLogEventAttributeValue("string", value)
                else -> SentryLogEventAttributeValue("string", value.toString())
            }
            logAttributes[key.toString()] = attrValue
        }
    }

    @UsedByGodot
    fun logRemoveAttribute(handle: Int, name: String) {
        getLog(handle)?.attributes?.remove(name)
    }

    @UsedByGodot
    fun releaseMetric(handle: Int) {
        metricsByHandle.get()?.remove(handle)
    }

    @UsedByGodot
    fun metricGetName(handle: Int): String {
        return getMetric(handle)?.name ?: ""
    }

    @UsedByGodot
    fun metricSetName(handle: Int, name: String) {
        getMetric(handle)?.name = name
    }

    @UsedByGodot
    fun metricGetType(handle: Int): String {
        return getMetric(handle)?.type ?: ""
    }

    @UsedByGodot
    fun metricSetType(handle: Int, type: String) {
        getMetric(handle)?.type = type
    }

    @UsedByGodot
    fun metricGetValue(handle: Int): Double {
        return getMetric(handle)?.value ?: 0.0
    }

    @UsedByGodot
    fun metricSetValue(handle: Int, value: Double) {
        getMetric(handle)?.value = value
    }

    @UsedByGodot
    fun metricGetUnit(handle: Int): String {
        return getMetric(handle)?.unit ?: ""
    }

    @UsedByGodot
    fun metricSetUnit(handle: Int, unit: String) {
        getMetric(handle)?.unit = unit
    }

    @UsedByGodot
    fun metricGetAttribute(handle: Int, name: String): Dictionary {
        // NOTE: Use Dictionary container for the value to avoid object wrapper creation.
        val attr = getMetric(handle)?.attributes?.get(name) ?: return Dictionary()
        val result = Dictionary()
        result["type"] = attr.type
        result["value"] = attr.value
        return result
    }

    @UsedByGodot
    fun metricSetAttribute(handle: Int, attributeData: Dictionary) {
        val metric = getMetric(handle) ?: return
        val name = attributeData["name"] as String
        val type = attributeData["type"] as String
        val value = attributeData["value"]
        val metricAttributes =
            metric.attributes ?: HashMap<String, SentryLogEventAttributeValue>().also { metric.attributes = it }
        metricAttributes[name] = SentryLogEventAttributeValue(type, value)
    }

    @UsedByGodot
    fun metricAddAttributes(handle: Int, attributes: Dictionary) {
        val metric = getMetric(handle) ?: return
        val metricAttributes =
            metric.attributes ?: HashMap<String, SentryLogEventAttributeValue>().also { metric.attributes = it }
        for ((key, value) in attributes) {
            val attrValue = when (value) {
                is Boolean -> SentryLogEventAttributeValue("boolean", value)
                is Int, is Long -> SentryLogEventAttributeValue("integer", value)
                is Float, is Double -> SentryLogEventAttributeValue("double", value)
                is String -> SentryLogEventAttributeValue("string", value)
                else -> SentryLogEventAttributeValue("string", value.toString())
            }
            metricAttributes[key.toString()] = attrValue
        }
    }

    @UsedByGodot
    fun metricRemoveAttribute(handle: Int, name: String) {
        getMetric(handle)?.attributes?.remove(name)
    }
}
