#include "ledger/infrastructure/sha256_password_hasher.h"

#include <array>
#include <cstdint>
#include <iomanip>
#include <random>
#include <sstream>

namespace ledger::infrastructure {

namespace {

constexpr std::array<std::uint32_t, 64> kRoundConstants = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U,
    0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
    0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U,
    0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
    0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU,
    0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
    0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
    0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
    0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U,
    0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U,
    0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
    0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U,
    0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
    0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U,
};

std::uint32_t rotateRight(std::uint32_t value, std::uint32_t count) {
    return (value >> count) | (value << (32U - count));
}

class Sha256 {
public:
    Sha256()
        : state_{0x6a09e667U, 0xbb67ae85U, 0x3c6ef372U, 0xa54ff53aU,
                 0x510e527fU, 0x9b05688cU, 0x1f83d9abU, 0x5be0cd19U} {
        buffer_.fill(0);
    }

    void update(std::string_view input) {
        for (unsigned char byte : input) {
            buffer_[bufferLength_++] = byte;
            if (bufferLength_ == 64) {
                transform();
                bitLength_ += 512;
                bufferLength_ = 0;
            }
        }
    }

    std::string hex() {
        const std::uint64_t totalBits =
            bitLength_ + static_cast<std::uint64_t>(bufferLength_) * 8;
        buffer_[bufferLength_++] = 0x80;
        if (bufferLength_ > 56) {
            while (bufferLength_ < 64) {
                buffer_[bufferLength_++] = 0;
            }
            transform();
            bufferLength_ = 0;
        }
        while (bufferLength_ < 56) {
            buffer_[bufferLength_++] = 0;
        }
        for (int i = 7; i >= 0; --i) {
            buffer_[bufferLength_++] =
                static_cast<std::uint8_t>((totalBits >> (i * 8)) & 0xFF);
        }
        transform();

        std::ostringstream stream;
        stream << std::hex << std::setfill('0');
        for (std::uint32_t value : state_) {
            stream << std::setw(8) << value;
        }
        return stream.str();
    }

private:
    void transform() {
        std::array<std::uint32_t, 64> words{};
        for (int i = 0; i < 16; ++i) {
            words[i] = (static_cast<std::uint32_t>(buffer_[i * 4]) << 24) |
                       (static_cast<std::uint32_t>(buffer_[i * 4 + 1]) << 16) |
                       (static_cast<std::uint32_t>(buffer_[i * 4 + 2]) << 8) |
                       static_cast<std::uint32_t>(buffer_[i * 4 + 3]);
        }
        for (int i = 16; i < 64; ++i) {
            const std::uint32_t s0 = rotateRight(words[i - 15], 7) ^
                                     rotateRight(words[i - 15], 18) ^
                                     (words[i - 15] >> 3);
            const std::uint32_t s1 = rotateRight(words[i - 2], 17) ^
                                     rotateRight(words[i - 2], 19) ^
                                     (words[i - 2] >> 10);
            words[i] = words[i - 16] + s0 + words[i - 7] + s1;
        }

        std::uint32_t a = state_[0];
        std::uint32_t b = state_[1];
        std::uint32_t c = state_[2];
        std::uint32_t d = state_[3];
        std::uint32_t e = state_[4];
        std::uint32_t f = state_[5];
        std::uint32_t g = state_[6];
        std::uint32_t h = state_[7];

        for (int i = 0; i < 64; ++i) {
            const std::uint32_t s1 = rotateRight(e, 6) ^ rotateRight(e, 11) ^
                                     rotateRight(e, 25);
            const std::uint32_t choice = (e & f) ^ ((~e) & g);
            const std::uint32_t temp1 =
                h + s1 + choice + kRoundConstants[i] + words[i];
            const std::uint32_t s0 = rotateRight(a, 2) ^ rotateRight(a, 13) ^
                                     rotateRight(a, 22);
            const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t temp2 = s0 + majority;

            h = g;
            g = f;
            f = e;
            e = d + temp1;
            d = c;
            c = b;
            b = a;
            a = temp1 + temp2;
        }

        state_[0] += a;
        state_[1] += b;
        state_[2] += c;
        state_[3] += d;
        state_[4] += e;
        state_[5] += f;
        state_[6] += g;
        state_[7] += h;
    }

    std::array<std::uint32_t, 8> state_;
    std::array<std::uint8_t, 64> buffer_{};
    std::uint64_t bitLength_ = 0;
    std::size_t bufferLength_ = 0;
};

std::string sha256(std::string_view input) {
    Sha256 hash;
    hash.update(input);
    return hash.hex();
}

constexpr int kIterations = 12000;

std::string generateSalt() {
    std::random_device device;
    std::mt19937_64 generator(device());
    std::uniform_int_distribution<int> distribution(0, 255);
    static const char* hex = "0123456789abcdef";
    std::string salt;
    salt.reserve(32);
    for (int i = 0; i < 16; ++i) {
        const int value = distribution(generator);
        salt.push_back(hex[value >> 4]);
        salt.push_back(hex[value & 0x0F]);
    }
    return salt;
}

}  // namespace

core::Result<domain::PasswordHash> Sha256PasswordHasher::hash(
    std::string_view password) const {
    const std::string salt = generateSalt();
    std::string digest = sha256(salt + ":" + std::string(password));
    for (int i = 0; i < kIterations; ++i) {
        digest = sha256(digest + ":" + salt);
    }
    domain::PasswordHash result;
    result.hash = std::move(digest);
    result.salt = salt;
    return core::Result<domain::PasswordHash>::success(std::move(result));
}

bool Sha256PasswordHasher::verify(std::string_view password,
                                  const domain::PasswordHash& hash) const {
    std::string digest = sha256(hash.salt + ":" + std::string(password));
    for (int i = 0; i < kIterations; ++i) {
        digest = sha256(digest + ":" + hash.salt);
    }
    if (digest.size() != hash.hash.size()) {
        return false;
    }
    unsigned char diff = 0;
    for (std::size_t i = 0; i < digest.size(); ++i) {
        diff |= static_cast<unsigned char>(digest[i] ^ hash.hash[i]);
    }
    return diff == 0;
}

}  // namespace ledger::infrastructure
