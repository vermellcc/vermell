#include <gtest/gtest.h>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/opensslv.h>
#include <openssl/ssl.h>

#include <memory>

namespace {

constexpr unsigned long minimum_openssl_version = 0x30500000UL;

static_assert(OPENSSL_VERSION_NUMBER >= minimum_openssl_version, "vermell_tls requires OpenSSL 3.5 or newer headers");

using SslContext = std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)>;
using Signature = std::unique_ptr<EVP_SIGNATURE, decltype(&EVP_SIGNATURE_free)>;
using Kem = std::unique_ptr<EVP_KEM, decltype(&EVP_KEM_free)>;

TEST(OpenSslCapabilities, RuntimeLibraryIsNotOlderThanTheHeaders) {
    EXPECT_GE(OpenSSL_version_num(), OPENSSL_VERSION_NUMBER) << OpenSSL_version(OPENSSL_VERSION);
}

TEST(OpenSslCapabilities, ProvidesMlDsa44Signatures) {
    const Signature signature(EVP_SIGNATURE_fetch(nullptr, "ML-DSA-44", nullptr), &EVP_SIGNATURE_free);
    EXPECT_NE(signature, nullptr);
}

TEST(OpenSslCapabilities, ProvidesMlKem768) {
    const Kem kem(EVP_KEM_fetch(nullptr, "ML-KEM-768", nullptr), &EVP_KEM_free);
    EXPECT_NE(kem, nullptr);
}

TEST(OpenSslCapabilities, Tls13ContextAcceptsPostQuantumGroupAndSignature) {
    const SslContext context(SSL_CTX_new(TLS_server_method()), &SSL_CTX_free);
    ASSERT_NE(context, nullptr);
    EXPECT_EQ(SSL_CTX_set_min_proto_version(context.get(), TLS1_3_VERSION), 1);
    EXPECT_EQ(SSL_CTX_set1_groups_list(context.get(), "X25519MLKEM768:X25519"), 1);
    EXPECT_EQ(SSL_CTX_set1_sigalgs_list(context.get(), "mldsa44"), 1);
}

} // namespace
