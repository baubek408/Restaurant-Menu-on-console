#include "pin.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <random>
#include <sstream>
#include <system_error>

#include "csv.hpp"

namespace {

constexpr std::array<std::uint32_t, 64> kRound = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4,
    0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe,
    0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f,
    0x4a7484aa, 0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7,
    0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85, 0x2e1b2138, 0x4d2c6dfc,
    0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b,
    0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116,
    0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7,
    0xc67178f2};

std::uint32_t rotr(std::uint32_t x, int n) { return (x >> n) | (x << (32 - n)); }

std::string bytes(const std::vector<std::uint8_t>& data) { return {data.begin(), data.end()}; }

std::vector<std::uint8_t> hmacSha256(const std::string& key, const std::string& message) {
    std::string block = key;
    if (block.size() > 64) {
        const auto digest = sha256(key);
        block.assign(digest.begin(), digest.end());
    }
    block.resize(64, '\0');
    std::string inner(64, '\0');
    std::string outer(64, '\0');
    for (std::size_t i = 0; i < 64; ++i) {
        inner[i] = static_cast<char>(block[i] ^ 0x36);
        outer[i] = static_cast<char>(block[i] ^ 0x5c);
    }
    const auto innerHash = sha256(inner + message);
    const auto result = sha256(outer + std::string(innerHash.begin(), innerHash.end()));
    return {result.begin(), result.end()};
}

std::optional<std::vector<std::uint8_t>> fromHex(const std::string& hex) {
    if (hex.size() % 2 != 0) {
        return std::nullopt;
    }
    std::vector<std::uint8_t> result;
    for (std::size_t i = 0; i < hex.size(); i += 2) {
        const auto digit = [](char c) -> int {
            if (c >= '0' && c <= '9') return c - '0';
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            return -1;
        };
        const int high = digit(hex[i]);
        const int low = digit(hex[i + 1]);
        if (high < 0 || low < 0) {
            return std::nullopt;
        }
        result.push_back(static_cast<std::uint8_t>(high * 16 + low));
    }
    return result;
}

}  // namespace

std::array<std::uint8_t, 32> sha256(const std::string& data) {
    std::array<std::uint32_t, 8> h = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
                                      0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    std::string message = data;
    const std::uint64_t bitLength = static_cast<std::uint64_t>(data.size()) * 8;
    message += static_cast<char>(0x80);
    while (message.size() % 64 != 56) {
        message += '\0';
    }
    for (int shift = 56; shift >= 0; shift -= 8) {
        message += static_cast<char>((bitLength >> shift) & 0xff);
    }

    for (std::size_t chunk = 0; chunk < message.size(); chunk += 64) {
        std::array<std::uint32_t, 64> w{};
        for (int i = 0; i < 16; ++i) {
            for (int b = 0; b < 4; ++b) {
                w[i] = (w[i] << 8) | static_cast<std::uint8_t>(message[chunk + i * 4 + b]);
            }
        }
        for (int i = 16; i < 64; ++i) {
            const std::uint32_t s0 = rotr(w[i - 15], 7) ^ rotr(w[i - 15], 18) ^ (w[i - 15] >> 3);
            const std::uint32_t s1 = rotr(w[i - 2], 17) ^ rotr(w[i - 2], 19) ^ (w[i - 2] >> 10);
            w[i] = w[i - 16] + s0 + w[i - 7] + s1;
        }
        auto [a, b, c, d, e, f, g, hh] = h;
        for (int i = 0; i < 64; ++i) {
            const std::uint32_t s1 = rotr(e, 6) ^ rotr(e, 11) ^ rotr(e, 25);
            const std::uint32_t choose = (e & f) ^ (~e & g);
            const std::uint32_t t1 = hh + s1 + choose + kRound[i] + w[i];
            const std::uint32_t s0 = rotr(a, 2) ^ rotr(a, 13) ^ rotr(a, 22);
            const std::uint32_t majority = (a & b) ^ (a & c) ^ (b & c);
            const std::uint32_t t2 = s0 + majority;
            hh = g;
            g = f;
            f = e;
            e = d + t1;
            d = c;
            c = b;
            b = a;
            a = t1 + t2;
        }
        const std::array<std::uint32_t, 8> add = {a, b, c, d, e, f, g, hh};
        for (int i = 0; i < 8; ++i) {
            h[i] += add[i];
        }
    }

    std::array<std::uint8_t, 32> digest{};
    for (int i = 0; i < 8; ++i) {
        for (int b = 0; b < 4; ++b) {
            digest[i * 4 + b] = static_cast<std::uint8_t>(h[i] >> (24 - b * 8));
        }
    }
    return digest;
}

std::vector<std::uint8_t> pbkdf2Sha256(const std::string& password,
                                       const std::vector<std::uint8_t>& salt,
                                       std::uint32_t iterations, std::size_t length) {
    std::vector<std::uint8_t> result;
    for (std::uint32_t block = 1; result.size() < length; ++block) {
        std::string first = bytes(salt);
        for (int shift = 24; shift >= 0; shift -= 8) {
            first += static_cast<char>((block >> shift) & 0xff);
        }
        std::vector<std::uint8_t> u = hmacSha256(password, first);
        std::vector<std::uint8_t> t = u;
        for (std::uint32_t i = 1; i < iterations; ++i) {
            u = hmacSha256(password, bytes(u));
            for (std::size_t j = 0; j < t.size(); ++j) {
                t[j] ^= u[j];
            }
        }
        result.insert(result.end(), t.begin(), t.end());
    }
    result.resize(length);
    return result;
}

std::string toHex(const std::vector<std::uint8_t>& data) {
    static const char* digits = "0123456789abcdef";
    std::string hex;
    for (std::uint8_t byte : data) {
        hex += digits[byte >> 4];
        hex += digits[byte & 0x0f];
    }
    return hex;
}

bool isValidPin(const std::string& pin) {
    return pin.size() >= 4 && pin.size() <= 8 &&
           std::all_of(pin.begin(), pin.end(), [](char c) { return c >= '0' && c <= '9'; });
}

std::string hashPin(const std::string& pin, std::uint32_t iterations) {
    std::random_device random;
    std::vector<std::uint8_t> salt(16);
    for (std::uint8_t& byte : salt) {
        byte = static_cast<std::uint8_t>(random() & 0xff);
    }
    return "pbkdf2-sha256$" + std::to_string(iterations) + "$" + toHex(salt) + "$" +
           toHex(pbkdf2Sha256(pin, salt, iterations, 32));
}

bool checkPin(const std::string& pin, const std::string& stored) {
    std::vector<std::string> parts;
    std::istringstream stream(stored);
    std::string part;
    while (std::getline(stream, part, '$')) {
        parts.push_back(part);
    }
    if (parts.size() != 4 || parts[0] != "pbkdf2-sha256" || parts[1].empty() ||
        parts[1].size() > 9 ||
        !std::all_of(parts[1].begin(), parts[1].end(), [](char c) { return c >= '0' && c <= '9'; })) {
        return false;
    }
    const std::uint32_t iterations = static_cast<std::uint32_t>(std::stoul(parts[1]));
    const auto salt = fromHex(parts[2]);
    const auto expected = fromHex(parts[3]);
    if (iterations == 0 || !salt || !expected || expected->empty()) {
        return false;
    }
    const std::vector<std::uint8_t> actual = pbkdf2Sha256(pin, *salt, iterations, expected->size());
    std::uint8_t difference = 0;  // compare every byte, so timing does not leak where they differ
    for (std::size_t i = 0; i < actual.size(); ++i) {
        difference |= actual[i] ^ (*expected)[i];
    }
    return difference == 0;
}

std::optional<std::string> loadPinHash(const std::filesystem::path& file) {
    std::error_code error;
    if (!std::filesystem::exists(file, error)) {
        return std::nullopt;
    }
    return trim(readTextFile(file));
}

bool savePinHash(const std::filesystem::path& file, const std::string& hash) {
    const std::filesystem::path temporary = file.string() + ".tmp";
    {
        std::ofstream out(temporary, std::ios::trunc);
        if (!out) {
            return false;
        }
        std::error_code error;
        std::filesystem::permissions(temporary,
                                     std::filesystem::perms::owner_read |
                                         std::filesystem::perms::owner_write,
                                     error);
        out << hash << '\n';
        if (!out.flush() || error) {
            return false;
        }
    }
    std::error_code error;
    std::filesystem::rename(temporary, file, error);
    return !error;
}

Lockout::Lockout(std::function<double()> clock) : clock_(std::move(clock)) {}

int Lockout::secondsLeft() const {
    return std::max(0, static_cast<int>(std::ceil(lockedUntil_ - clock_())));
}

void Lockout::record(bool success) {
    if (success) {
        failures_ = 0;
        return;
    }
    if (++failures_ >= kMaxAttempts) {
        failures_ = 0;
        lockedUntil_ = clock_() + kLockSeconds;
    }
}

double steadySeconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
