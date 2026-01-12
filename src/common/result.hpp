#pragma once

#include "common/error.hpp"
#include <optional>
#include <variant>

namespace asmwasm {

template<typename T>
class Result {
public:
    Result(T value) : data_(std::move(value)) {}
    Result(Error error) : data_(std::move(error)) {}

    bool ok() const { return std::holds_alternative<T>(data_); }
    explicit operator bool() const { return ok(); }

    T& value() & { return std::get<T>(data_); }
    const T& value() const& { return std::get<T>(data_); }
    T&& value() && { return std::move(std::get<T>(data_)); }

    T* operator->() { return &std::get<T>(data_); }
    const T* operator->() const { return &std::get<T>(data_); }
    T& operator*() & { return std::get<T>(data_); }
    const T& operator*() const& { return std::get<T>(data_); }
    T&& operator*() && { return std::move(std::get<T>(data_)); }

    Error& error() & { return std::get<Error>(data_); }
    const Error& error() const& { return std::get<Error>(data_); }
    Error&& error() && { return std::move(std::get<Error>(data_)); }

    template<typename F>
    auto map(F&& f) -> Result<decltype(f(std::declval<T>()))> {
        if (ok()) {
            return f(value());
        }
        return error();
    }

    template<typename F>
    auto and_then(F&& f) -> decltype(f(std::declval<T>())) {
        if (ok()) {
            return f(value());
        }
        return error();
    }

private:
    std::variant<T, Error> data_;
};

template<>
class Result<void> {
public:
    Result() : error_(std::nullopt) {}
    Result(Error error) : error_(std::move(error)) {}

    bool ok() const { return !error_.has_value(); }
    explicit operator bool() const { return ok(); }

    Error& error() { return *error_; }
    const Error& error() const { return *error_; }

    template<typename F>
    auto and_then(F&& f) -> decltype(f()) {
        if (ok()) {
            return f();
        }
        return *error_;
    }

private:
    std::optional<Error> error_;
};

#define TRY(expr)                     \
    do {                              \
        auto _result = (expr);        \
        if (!_result.ok()) {          \
            return _result.error();   \
        }                             \
    } while (0)

#define TRY_ASSIGN(var, expr)         \
    auto _result_##var = (expr);      \
    if (!_result_##var.ok()) {        \
        return _result_##var.error(); \
    }                                 \
    var = std::move(*_result_##var)

}  // namespace asmwasm
