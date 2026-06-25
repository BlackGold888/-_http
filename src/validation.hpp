#pragma once

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

#include "models.hpp"

enum class ValidationStatus {
    Ok,
    ValidationError,
    RoleForbidden
};

struct ValidationResult {
    ValidationStatus         status = ValidationStatus::ValidationError;
    std::vector<std::string> errors;
    RegisterRequest          request;

    bool ok() const { return status == ValidationStatus::Ok; }
};

ValidationResult validate_register_request(const nlohmann::json& body);
