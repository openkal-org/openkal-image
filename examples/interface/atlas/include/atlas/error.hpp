#pragma once
#include <stdexcept>
#include <string>

namespace atlas {

/// What the library throws. A program catches it as this, or as the standard class it derives from.
class error : public std::runtime_error {
public:
    error(const std::string& what, int code);
    explicit error(const char* what) : error(std::string(what), 0) {}
    int code() const noexcept { return code_; }

private:
    int code_;
};

/// One of them that has the constructors of its base.
class unknown_place : public error {
public:
    using error::error;
    std::string place() const;
};

/// One that derives from none of the standard library: the package says that it is thrown.
struct closed_road {
    int number;
};

}  // namespace atlas
