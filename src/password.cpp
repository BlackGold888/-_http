#include "password.hpp"

#include <sodium.h>

#include <array>
#include <stdexcept>

namespace password {

void init() {
    if (sodium_init() < 0) {
        throw std::runtime_error("failed to initialize libsodium");
    }
}

std::string hash(const std::string& plaintext) {
    std::array<char, crypto_pwhash_STRBYTES> out{};
    if (crypto_pwhash_str(
            out.data(),
            plaintext.data(),
            plaintext.size(),
            crypto_pwhash_OPSLIMIT_INTERACTIVE,
            crypto_pwhash_MEMLIMIT_INTERACTIVE) != 0) {
        throw std::runtime_error("password hashing failed");
    }
    return std::string(out.data());
}

bool verify(const std::string& stored_hash, const std::string& plaintext) {
    return crypto_pwhash_str_verify(
               stored_hash.c_str(),
               plaintext.data(),
               plaintext.size()) == 0;
}

}
