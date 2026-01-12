#pragma once

#include <asmwasm/types.hpp>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace asmwasm {

class Instance;
class Engine;

struct Error {
    std::string message;

    Error(std::string msg) : message(std::move(msg)) {}
};

template<typename T>
class Result {
public:
    Result(T value) : data_(std::move(value)) {}
    Result(Error error) : data_(std::move(error)) {}

    bool ok() const { return std::holds_alternative<T>(data_); }
    explicit operator bool() const { return ok(); }

    T& value() { return std::get<T>(data_); }
    const T& value() const { return std::get<T>(data_); }
    T* operator->() { return &std::get<T>(data_); }
    const T* operator->() const { return &std::get<T>(data_); }
    T& operator*() { return std::get<T>(data_); }
    const T& operator*() const { return std::get<T>(data_); }

    Error& error() { return std::get<Error>(data_); }
    const Error& error() const { return std::get<Error>(data_); }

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

private:
    std::optional<Error> error_;
};

class Instance {
public:
    ~Instance();
    Instance(Instance&&) noexcept;
    Instance& operator=(Instance&&) noexcept;

    bool hasExport(std::string_view name) const;
    std::vector<std::string> exportedFunctions() const;

private:
    friend class Engine;
    Instance();
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

class Engine {
public:
    Engine();
    ~Engine();

    Result<Instance> instantiate(std::span<const uint8_t> wasm_bytes);
    Result<std::vector<Value>> invoke(Instance& instance,
                                      std::string_view func_name,
                                      std::span<const Value> args);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

}  // namespace asmwasm
