using System;
using System.Net.Http;
using System.Net.Security;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using System.Text;
using Sentry.Godot.Interop;

namespace Sentry.Godot.Internal;

/// <summary>
/// Lets the .NET SDK's own uploads to sentry.io trust a bundled ISRG Root X1 on Android 7.1 (API 25) and older.
/// </summary>
/// <remarks>
/// Let's Encrypt certificates chain to ISRG Root X1, which Android 7.1 (API 25) and older may lack. The .NET SDK's
/// root CA fallback is compiled only into its Android targets. Godot builds C# against plain <c>net8.0</c> and runs
/// it on Mono, so that code is not included, and the SDK's <see cref="HttpClientHandler"/> validates certificates
/// against the Android system store alone.
///
/// The handler keeps the platform's validation and only steps in when it fails with chain errors alone: it then
/// rebuilds the chain from the certificates the server sent, with the bundled root as the only trust anchor. Host
/// name mismatches and other errors still fail, and so does anything that throws. It applies only to sentry.io DSNs
/// and only when the user has not set <see cref="SentryOptions.CreateHttpMessageHandler"/>; the game's own
/// connections are untouched.
/// </remarks>
internal static partial class AndroidRootCaHandler
{
    // Android 7.1.1 added ISRG Root X1; API 25 also covers Android 7.1, which lacks it.
    private const int LastAndroidSdkIntWithoutIsrgRootX1 = 25;

    // id-kp-serverAuth.
    private const string ServerAuthenticationOid = "1.3.6.1.5.5.7.3.1";

    // SHA-256 of the DER of ISRG Root X1.
    internal const string IsrgRootX1Sha256 = "96BCEC06264976F37460779ACF28C5A7CFE8A3C0AAE11A8FFCEE05C0BDDF08C6";

    // https://letsencrypt.org/certs/isrgrootx1.pem
    internal const string IsrgRootX1Pem =
        """
        -----BEGIN CERTIFICATE-----
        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
        -----END CERTIFICATE-----
        """;

    /// <summary>
    /// Sets <see cref="SentryOptions.CreateHttpMessageHandler"/> when the app runs on Android 7.1 or older with a
    /// sentry.io DSN and the user has not set their own handler. Leaves the options unchanged on any failure.
    /// </summary>
    internal static void Configure(SentryGodotOptions options)
    {
        try
        {
            if (!NativeBridge.IsAndroid() || !ShouldApply(options, GetAndroidSdkInt()))
            {
                return;
            }

            var trustAnchor = LoadTrustAnchor(IsrgRootX1Pem);
            if (trustAnchor is null)
            {
                GodotLog.Error("The bundled ISRG Root X1 doesn't match its SHA-256 fingerprint. Not trusting it.");
                return;
            }

            options.CreateHttpMessageHandler = () => new HttpClientHandler
            {
                ServerCertificateCustomValidationCallback = (request, certificate, chain, errors) =>
                    Validate(request.RequestUri?.Host, certificate, chain, errors, trustAnchor)
            };
            GodotLog.Debug("Android 7.1 or older with a sentry.io DSN: the SDK's uploads also trust the bundled ISRG Root X1.");
        }
        catch (Exception e)
        {
            GodotLog.Error($"Failed to set up trust of the bundled ISRG Root X1: {e}");
        }
    }

    /// <summary>
    /// Whether the handler applies: the user has not set <see cref="SentryOptions.CreateHttpMessageHandler"/>, the
    /// DSN host is sentry.io or a subdomain of it, and the device runs Android 7.1 (API 25) or older.
    /// </summary>
    internal static bool ShouldApply(SentryOptions options, int sdkInt) =>
        options.CreateHttpMessageHandler is null
        && IsSentrySaasDsn(options.Dsn)
        && sdkInt is > 0 and <= LastAndroidSdkIntWithoutIsrgRootX1;

    /// <summary>
    /// Whether the DSN's host is sentry.io or a subdomain of it (case-insensitive, one trailing dot allowed).
    /// </summary>
    internal static bool IsSentrySaasDsn(string? dsn)
    {
        if (string.IsNullOrWhiteSpace(dsn) || !Uri.TryCreate(dsn, UriKind.Absolute, out var uri))
        {
            return false;
        }

        var host = uri.Host;
        if (host.EndsWith('.'))
        {
            host = host[..^1];
        }
        return host.Equals("sentry.io", StringComparison.OrdinalIgnoreCase)
               || host.EndsWith(".sentry.io", StringComparison.OrdinalIgnoreCase);
    }

    /// <summary>
    /// The certificate in <paramref name="pem"/>, or <c>null</c> when its SHA-256 isn't <see cref="IsrgRootX1Sha256"/>.
    /// </summary>
    internal static X509Certificate2? LoadTrustAnchor(string pem)
    {
        var certificate = X509Certificate2.CreateFromPem(pem);
        if (Convert.ToHexString(SHA256.HashData(certificate.RawData)) == IsrgRootX1Sha256)
        {
            return certificate;
        }
        certificate.Dispose();
        return null;
    }

    /// <summary>
    /// The certificate validation callback: <see cref="IsTrusted"/>, logged, and <c>false</c> if it throws.
    /// </summary>
    internal static bool Validate(string? host, X509Certificate2? certificate, X509Chain? platformChain,
        SslPolicyErrors errors, X509Certificate2 trustAnchor)
    {
        if (errors == SslPolicyErrors.None)
        {
            return true;
        }

        try
        {
            if (IsTrusted(certificate, platformChain, errors, trustAnchor))
            {
                GodotLog.Debug($"Accepting the certificate of '{host}': its chain verifies to the bundled ISRG Root X1.");
                return true;
            }
            GodotLog.Warn($"Rejecting the certificate of '{host}': {errors}.");
            return false;
        }
        catch (Exception e)
        {
            GodotLog.Error($"Rejecting the certificate of '{host}': checking it against ISRG Root X1 failed: {e}");
            return false;
        }
    }

    /// <summary>
    /// Accepts when the platform found no errors, or when its only error is the chain and the chain from the
    /// server-sent certificates verifies to <paramref name="trustAnchor"/> at <paramref name="verificationTime"/>
    /// (now when <c>null</c>) for server authentication. Rejects everything else.
    /// </summary>
    internal static bool IsTrusted(X509Certificate2? certificate, X509Chain? platformChain, SslPolicyErrors errors,
        X509Certificate2 trustAnchor, DateTime? verificationTime = null)
    {
        if (errors == SslPolicyErrors.None)
        {
            return true;
        }
        if (errors != SslPolicyErrors.RemoteCertificateChainErrors || certificate is null)
        {
            return false;
        }

        using var chain = new X509Chain();
        chain.ChainPolicy.TrustMode = X509ChainTrustMode.CustomRootTrust;
        chain.ChainPolicy.CustomTrustStore.Add(trustAnchor);
        // Matches SocketsHttpHandler's default (no revocation checks).
        chain.ChainPolicy.RevocationMode = X509RevocationMode.NoCheck;
        // Like SslStream's own chain policy: the certificate must be valid for server authentication.
        chain.ChainPolicy.ApplicationPolicy.Add(new Oid(ServerAuthenticationOid));
        if (verificationTime is { } time)
        {
            chain.ChainPolicy.VerificationTime = time;
        }
        if (platformChain is not null)
        {
            // SslStream puts the certificates the server sent into the policy's ExtraStore.
            chain.ChainPolicy.ExtraStore.AddRange(platformChain.ChainPolicy.ExtraStore);
            foreach (var element in platformChain.ChainElements)
            {
                chain.ChainPolicy.ExtraStore.Add(element.Certificate);
            }
        }
        return chain.Build(certificate);
    }

    /// <summary>
    /// The device's API level from <c>ro.build.version.sdk</c>, or 0 when it can't be read.
    /// </summary>
    /// <remarks>
    /// <see cref="OperatingSystem.IsAndroid"/> returns false on Godot Android, and there is no Android API to ask
    /// from here, so this reads the system property through libc.
    /// </remarks>
    private static unsafe int GetAndroidSdkInt()
    {
        try
        {
            const int PropValueMax = 92;
            byte* value = stackalloc byte[PropValueMax];
            var length = __system_property_get("ro.build.version.sdk", value);
            if (length > 0 && int.TryParse(Encoding.ASCII.GetString(value, length), out var sdkInt))
            {
                return sdkInt;
            }
            GodotLog.Warn("Failed to read the Android API level from ro.build.version.sdk. Not trusting the bundled ISRG Root X1.");
        }
        catch (Exception e)
        {
            GodotLog.Warn($"Failed to read the Android API level: {e.Message}. Not trusting the bundled ISRG Root X1.");
        }
        return 0;
    }

    [LibraryImport("libc", StringMarshalling = StringMarshalling.Utf8)]
    private static unsafe partial int __system_property_get(string name, byte* value);
}
