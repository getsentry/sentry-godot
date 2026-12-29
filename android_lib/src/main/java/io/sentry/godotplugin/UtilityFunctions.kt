package io.sentry.godotplugin

import io.sentry.SentryLevel
import io.sentry.SentryLogLevel
import io.sentry.SentryReplayOptions.SentryReplayQuality
import io.sentry.SpanStatus
import java.util.Date
import java.time.Instant
import kotlin.text.toIntOrNull as parseIntOrNull
import kotlin.text.toLongOrNull as parseLongOrNull

fun Int.toSentryLevel(): SentryLevel =
    when (this) {
        0 -> SentryLevel.DEBUG
        1 -> SentryLevel.INFO
        2 -> SentryLevel.WARNING
        3 -> SentryLevel.ERROR
        4 -> SentryLevel.FATAL
        else -> SentryLevel.ERROR
    }

fun Int.toSentryLogLevel(): SentryLogLevel =
    when (this) {
        0 -> SentryLogLevel.TRACE
        1 -> SentryLogLevel.DEBUG
        2 -> SentryLogLevel.INFO
        3 -> SentryLogLevel.WARN
        4 -> SentryLogLevel.ERROR
        5 -> SentryLogLevel.FATAL
        else -> SentryLogLevel.INFO
    }

fun Int.toSentrySpanStatus(): SpanStatus =
    when (this) {
        0 -> SpanStatus.OK
        // Sentry maps a failure reported without further detail to "unknown_error".
        else -> SpanStatus.UNKNOWN_ERROR
    }

fun Int.toSentryReplayQuality(): SentryReplayQuality =
    when (this) {
        0 -> SentryReplayQuality.LOW
        1 -> SentryReplayQuality.MEDIUM
        2 -> SentryReplayQuality.HIGH
        else -> SentryReplayQuality.MEDIUM
    }

fun SentryLevel.toInt(): Int =
    when (this) {
        SentryLevel.DEBUG -> 0
        SentryLevel.INFO -> 1
        SentryLevel.WARNING -> 2
        SentryLevel.ERROR -> 3
        SentryLevel.FATAL -> 4
    }

fun SentryLogLevel.toInt(): Int =
    when (this) {
        SentryLogLevel.TRACE -> 0
        SentryLogLevel.DEBUG -> 1
        SentryLogLevel.INFO -> 2
        SentryLogLevel.WARN -> 3
        SentryLogLevel.ERROR -> 4
        SentryLogLevel.FATAL -> 5
    }

fun Long.microsecondsToTimestamp(): Date {
    val millis = this / 1_000
    return Date(millis)
}

fun Date.toMicros(): Long {
    val date: Date = this@toMicros
    return date.time * 1000
}

// NOTE: Godot 4.6+ boxes Variant ints as java.lang.Long, older versions as java.lang.Integer.
//       Use these conversion helpers to normalize.

fun Any?.toIntOrThrow(): Int =
    when (this) {
        is Int -> this
        is Long -> this.toInt()
        else -> throw IllegalArgumentException("Expected Int or Long, got ${this?.let { it::class } ?: "null"}")
    }

fun Any?.toLongOrThrow(): Long =
    when (this) {
        is Int -> this.toLong()
        is Long -> this
        else -> throw IllegalArgumentException("Expected Int or Long, got ${this?.let { it::class } ?: "null"}")
    }

fun Any?.toDoubleOrThrow(): Double =
    when (this) {
        is Double -> this
        is Float -> this.toDouble()
        is Int -> this.toDouble()
        is Long -> this.toDouble()
        else -> throw IllegalArgumentException("Expected a number, got ${this?.let { it::class } ?: "null"}")
    }

fun Any?.toIntOrNull(): Int? =
    when (this) {
        is Int -> this
        is Long -> this.toInt()
        is Short -> this.toInt()
        is Byte -> this.toInt()
        is Number -> this.toInt()
        is String -> this.parseIntOrNull()
        else -> null
    }

fun Any?.toLongOrNull(): Long? =
    when (this) {
        is Long -> this
        is Int -> this.toLong()
        is Short -> this.toLong()
        is Byte -> this.toLong()
        is Number -> this.toLong()
        is String -> this.parseLongOrNull()
        else -> null
    }
