#pragma once

#include <string>

namespace password {

void init();
std::string hash(const std::string& plaintext);
bool verify(const std::string& stored_hash, const std::string& plaintext);

}
