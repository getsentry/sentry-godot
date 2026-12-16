using System;
using System.IO;
using System.Linq;
using System.Net.Http;
using System.Net.Security;
using System.Security.Cryptography;
using System.Security.Cryptography.X509Certificates;
using Sentry.Godot.Internal;
using Xunit;

namespace Sentry.Godot.Tests;

public class AndroidRootCaHandlerTests
{
    // Inside the validity periods of the captured chains in Fixtures/.
    private static readonly DateTime FixtureTime = new(2026, 12, 16, 12, 0, 0, DateTimeKind.Utc);

    private static readonly X509Certificate2 IsrgRootX1 =
        AndroidRootCaHandler.LoadTrustAnchor(AndroidRootCaHandler.IsrgRootX1Pem)!;

    [Theory]
    [InlineData("https://key@o1.ingest.us.sentry.io/1", true)]
    [InlineData("https://key@sentry.io/1", true)]
    [InlineData("https://key@SENTRY.IO/1", true)]
    [InlineData("https://key@o1.ingest.Sentry.Io./1", true)]
    [InlineData("https://key@sentry.io:443/1", true)]
    [InlineData("https://key@evilsentry.io/1", false)]
    [InlineData("https://key@sentry.io.example.com/1", false)]
    [InlineData("https://key@self-hosted.example.com/1", false)]
    [InlineData("https://key@sentry.io../1", false)]
    [InlineData("not a dsn", false)]
    [InlineData("", false)]
    [InlineData(" ", false)]
    [InlineData(null, false)]
    public void IsSentrySaasDsn(string? dsn, bool expected) =>
        Assert.Equal(expected, AndroidRootCaHandler.IsSentrySaasDsn(dsn));

    [Theory]
    [InlineData(24, true)]
    [InlineData(25, true)]
    [InlineData(26, false)]
    [InlineData(34, false)]
    [InlineData(0, false)]
    [InlineData(-1, false)]
    public void ShouldApply_DependsOnApiLevel(int sdkInt, bool expected) =>
        Assert.Equal(expected, AndroidRootCaHandler.ShouldApply(new SentryOptions { Dsn = "https://key@o1.ingest.sentry.io/1" }, sdkInt));

    [Fact]
    public void ShouldApply_SelfHostedDsn_False() =>
        Assert.False(AndroidRootCaHandler.ShouldApply(new SentryOptions { Dsn = "https://key@sentry.example.com/1" }, 24));

    [Fact]
    public void ShouldApply_UserHandler_False()
    {
        var options = new SentryOptions
        {
            Dsn = "https://key@o1.ingest.sentry.io/1",
            CreateHttpMessageHandler = () => new HttpClientHandler()
        };
        Assert.False(AndroidRootCaHandler.ShouldApply(options, 24));
    }

    [Fact]
    public void LoadTrustAnchor_BundledRoot_IsIsrgRootX1()
    {
        Assert.Equal("CN=ISRG Root X1, O=Internet Security Research Group, C=US", IsrgRootX1.Subject);
        Assert.Equal(AndroidRootCaHandler.IsrgRootX1Sha256, Convert.ToHexString(SHA256.HashData(IsrgRootX1.RawData)));
    }

    [Fact]
    public void LoadTrustAnchor_OtherCertificate_Null()
    {
        using var other = CreateRoot("CN=ISRG Root X1, O=Internet Security Research Group, C=US");
        Assert.Null(AndroidRootCaHandler.LoadTrustAnchor(other.ExportCertificatePem()));
    }

    [Theory]
    [InlineData("letsencrypt.org.pem")] // ECDSA: leaf <- YE1 <- Root YE <- ISRG Root X2 <- ISRG Root X1
    [InlineData("community.letsencrypt.org.pem")] // RSA: leaf <- YR1 <- Root YR <- ISRG Root X1
    public void IsTrusted_RealChainWithChainErrors_True(string fixture)
    {
        var (leaf, platformChain) = LoadServerChain(fixture);
        Assert.True(AndroidRootCaHandler.IsTrusted(leaf, platformChain, SslPolicyErrors.RemoteCertificateChainErrors, IsrgRootX1, FixtureTime));
    }

    [Theory]
    [InlineData("letsencrypt.org.pem")]
    [InlineData("community.letsencrypt.org.pem")]
    public void IsTrusted_RealChainWithUnrelatedAnchor_False(string fixture)
    {
        var (leaf, platformChain) = LoadServerChain(fixture);
        using var unrelated = CreateRoot("CN=Unrelated Root");
        Assert.False(AndroidRootCaHandler.IsTrusted(leaf, platformChain, SslPolicyErrors.RemoteCertificateChainErrors, unrelated, FixtureTime));
    }

    [Theory]
    [InlineData(SslPolicyErrors.RemoteCertificateNameMismatch)]
    [InlineData(SslPolicyErrors.RemoteCertificateNotAvailable)]
    [InlineData(SslPolicyErrors.RemoteCertificateChainErrors | SslPolicyErrors.RemoteCertificateNameMismatch)]
    [InlineData(SslPolicyErrors.RemoteCertificateChainErrors | SslPolicyErrors.RemoteCertificateNotAvailable)]
    public void IsTrusted_OtherErrors_False(SslPolicyErrors errors)
    {
        var (leaf, platformChain) = LoadServerChain("community.letsencrypt.org.pem");
        Assert.False(AndroidRootCaHandler.IsTrusted(leaf, platformChain, errors, IsrgRootX1, FixtureTime));
    }

    [Fact]
    public void IsTrusted_NoErrors_True() =>
        Assert.True(AndroidRootCaHandler.IsTrusted(null, null, SslPolicyErrors.None, IsrgRootX1));

    [Fact]
    public void IsTrusted_NoCertificate_False() =>
        Assert.False(AndroidRootCaHandler.IsTrusted(null, null, SslPolicyErrors.RemoteCertificateChainErrors, IsrgRootX1));

    [Fact]
    public void IsTrusted_ExpiredLeaf_False()
    {
        var (leaf, platformChain) = LoadServerChain("community.letsencrypt.org.pem");
        var afterExpiry = leaf.NotAfter.ToUniversalTime().AddDays(1);
        Assert.False(AndroidRootCaHandler.IsTrusted(leaf, platformChain, SslPolicyErrors.RemoteCertificateChainErrors, IsrgRootX1, afterExpiry));
    }

    [Fact]
    public void IsTrusted_SelfSignedServerCertificate_False()
    {
        using var selfSigned = CreateRoot("CN=self-signed.example.com");
        using var platformChain = new X509Chain();
        platformChain.ChainPolicy.ExtraStore.Add(selfSigned);
        Assert.False(AndroidRootCaHandler.IsTrusted(selfSigned, platformChain, SslPolicyErrors.RemoteCertificateChainErrors, IsrgRootX1));
    }

    [Fact]
    public void IsTrusted_ServerSendsImpostorRoot_False()
    {
        // A root with ISRG Root X1's name but another key, sent by the server along with a leaf it signed.
        using var impostor = CreateRoot("CN=ISRG Root X1, O=Internet Security Research Group, C=US");
        using var leaf = CreateLeaf(impostor, "CN=o1.ingest.sentry.io");
        using var platformChain = new X509Chain();
        platformChain.ChainPolicy.ExtraStore.Add(leaf);
        platformChain.ChainPolicy.ExtraStore.Add(impostor);
        Assert.False(AndroidRootCaHandler.IsTrusted(leaf, platformChain, SslPolicyErrors.RemoteCertificateChainErrors, IsrgRootX1));
    }

    [Theory]
    [InlineData("1.3.6.1.5.5.7.3.1", true)] // server authentication
    [InlineData("1.3.6.1.5.5.7.3.2", false)] // client authentication only
    public void IsTrusted_RequiresServerAuthenticationEku(string ekuOid, bool expected)
    {
        using var root = CreateRoot("CN=Test Root");
        using var leaf = CreateLeaf(root, "CN=o1.ingest.sentry.io", ekuOid);
        using var platformChain = new X509Chain();
        platformChain.ChainPolicy.ExtraStore.Add(leaf);
        Assert.Equal(expected, AndroidRootCaHandler.IsTrusted(leaf, platformChain, SslPolicyErrors.RemoteCertificateChainErrors, root));
    }

    [Fact]
    public void Validate_NoErrors_True() =>
        Assert.True(AndroidRootCaHandler.Validate("sentry.io", null, null, SslPolicyErrors.None, IsrgRootX1));

    private static (X509Certificate2 Leaf, X509Chain PlatformChain) LoadServerChain(string fixture)
    {
        var certificates = new X509Certificate2Collection();
        certificates.ImportFromPemFile(Path.Combine(AppContext.BaseDirectory, "Fixtures", fixture));
        // Like SslStream on Android: the certificates the server sent go into the policy's ExtraStore.
        var platformChain = new X509Chain();
        platformChain.ChainPolicy.ExtraStore.AddRange(certificates);
        return (certificates.First(), platformChain);
    }

    private static X509Certificate2 CreateRoot(string subject)
    {
        using var key = ECDsa.Create(ECCurve.NamedCurves.nistP256);
        var request = new CertificateRequest(subject, key, HashAlgorithmName.SHA256);
        request.CertificateExtensions.Add(new X509BasicConstraintsExtension(true, false, 0, true));
        request.CertificateExtensions.Add(new X509KeyUsageExtension(X509KeyUsageFlags.KeyCertSign, true));
        var now = DateTimeOffset.UtcNow;
        return request.CreateSelfSigned(now.AddDays(-1), now.AddYears(1));
    }

    private static X509Certificate2 CreateLeaf(X509Certificate2 issuer, string subject, string? ekuOid = null)
    {
        using var key = ECDsa.Create(ECCurve.NamedCurves.nistP256);
        var request = new CertificateRequest(subject, key, HashAlgorithmName.SHA256);
        request.CertificateExtensions.Add(new X509BasicConstraintsExtension(false, false, 0, false));
        if (ekuOid is not null)
        {
            request.CertificateExtensions.Add(new X509EnhancedKeyUsageExtension(new OidCollection { new Oid(ekuOid) }, false));
        }
        var now = DateTimeOffset.UtcNow;
        var serial = new byte[] { 1, 2, 3, 4 };
        return request.Create(issuer, now.AddHours(-1), now.AddDays(30), serial);
    }
}
