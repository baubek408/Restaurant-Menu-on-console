#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

// SHA-256 (FIPS 180-4) and PBKDF2-HMAC-SHA256 (RFC 8018), so no library is needed.
std::array<std::uint8_t, 32> sha256(const std::string& data);
std::vector<std::uint8_t> pbkdf2Sha256(const std::string& password,
                                       const std::vector<std::uint8_t>& salt,
                                       std::uint32_t iterations, std::size_t length);
std::string toHex(const std::vector<std::uint8_t>& bytes);

constexpr std::uint32_t kPinIterations = 100000;

bool isValidPin(const std::string& pin);  // 4 to 8 digits

// The PIN is never stored, only "pbkdf2-sha256$<iterations>$<salt hex>$<hash hex>".
std::string hashPin(const std::string& pin, std::uint32_t iterations = kPinIterations);
bool checkPin(const std::string& pin, const std::string& stored);

std::optional<std::string> loadPinHash(const std::filesystem::path& file);  // nothing if no file
bool savePinHash(const std::filesystem::path& file, const std::string& hash);  // readable only by you

// After kMaxAttempts wrong PINs in a row, refuse new attempts for kLockSeconds.
class Lockout {
public:
    static constexpr int kMaxAttempts = 3;
    static constexpr int kLockSeconds = 60;

    explicit Lockout(std::function<double()> clock);

    int secondsLeft() const;
    void record(bool success);

private:
    std::function<double()> clock_;
    int failures_ = 0;
    double lockedUntil_ = 0;
};

double steadySeconds();
