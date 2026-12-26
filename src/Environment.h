#pragma once
// A scope: variables plus a link to the enclosing scope. The VM keeps one global
// scope and gives each function call a fresh scope whose parent is the global
// scope, so scope is per function (like Python): a function sees globals, never
// its caller's locals.
#include "Value.h"
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>

class Environment {
public:
    explicit Environment(std::shared_ptr<Environment> parent = nullptr) : parent_(std::move(parent)) {}

    // `type` is "" for `var` or a type name for an annotated declaration (`number x`).
    // An annotation sticks until the next annotated declaration of the same name:
    // a later `var x`, loop init or `catch (x)` must still match it.
    // One try_emplace keeps this to a single hash lookup (it runs for every call parameter).
    void define(const std::string& name, const NovaValue& value, const std::string& type) {
        checkType(name, type, value);
        auto [it, fresh] = vars_.try_emplace(name);       // one hash lookup
        Slot& slot = it->second;
        if (!fresh && type.empty()) checkType(name, slot.type, value);   // untyped redeclare keeps the type
        slot.value = value;
        if (!type.empty()) slot.type = type;
    }

    const NovaValue& get(const std::string& name) { return find(name).value; }

    void set(const std::string& name, const NovaValue& value) {
        Slot& slot = find(name);
        checkType(name, slot.type, value);
        slot.value = value;
    }

private:
    struct Slot { NovaValue value; std::string type; };
    std::unordered_map<std::string, Slot> vars_;
    std::shared_ptr<Environment> parent_;

    Slot& find(const std::string& name) {
        for (Environment* env = this; env; env = env->parent_.get()) {
            auto it = env->vars_.find(name);
            if (it != env->vars_.end()) return it->second;
        }
        throw std::runtime_error("Undefined variable: " + name);
    }

    static void checkType(const std::string& name, const std::string& type, const NovaValue& value) {
        if (!type.empty() && type != typeName(value))
            throw std::runtime_error("Type mismatch: '" + name + "' is " + type + ", got " + typeName(value));
    }
};
