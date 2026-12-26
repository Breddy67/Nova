#include "Value.h"
#include <cmath>
#include <algorithm>
#include <cstdio>

namespace {
// Lets std::visit take a set of lambdas, one per alternative.
template <class... Fs> struct Overload : Fs... { using Fs::operator()...; };
template <class... Fs> Overload(Fs...) -> Overload<Fs...>;

std::string numberToString(double v) {
    if (v == std::floor(v) && std::fabs(v) <= 9007199254740992.0) return std::to_string(static_cast<long long>(v));
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.15g", v);   // 15 significant digits, no trailing zeros
    return buf;
}

std::vector<const void*> printing;   // containers whose toString is running
template <class T> const void* identity(const std::shared_ptr<T>& p) { return p.get(); }
template <class T> const void* identity(const T&) { return nullptr; }

std::string joinItems(const std::vector<NovaValue>& items) {
    std::string out = "[";
    for (size_t i = 0; i < items.size(); ++i) out += (i ? ", " : "") + toString(items[i]);
    return out + "]";
}
}  // namespace

std::string typeName(const NovaValue& v) {
    static const char* names[] = {"null", "bool", "number", "string", "bunch",
                                  "map",  "stack", "queue", "heap",   "linkedlist"};
    return names[v.index()];   // must stay in the same order as the NovaValue alternatives
}

std::string toString(const NovaValue& value) {
    // A container already being printed means it contains itself: print [...] (like Python).
    const void* id = std::visit([](const auto& v) { return identity(v); }, value);
    if (id && std::find(printing.begin(), printing.end(), id) != printing.end()) return "[...]";
    if (id) printing.push_back(id);
    struct Pop { const void* id; ~Pop() { if (id) printing.pop_back(); } } pop{id};
    return std::visit(Overload{
        [](std::nullptr_t) -> std::string { return "null"; },
        [](bool b) -> std::string { return b ? "true" : "false"; },
        [](double d) { return numberToString(d); },
        [](const std::string& s) { return s; },
        [](const std::shared_ptr<NovaBunch>& b) { return joinItems(b->items); },
        [](const std::shared_ptr<NovaMap>& m) {
            std::string out = "{";
            for (size_t i = 0; i < m->entries.size(); ++i)
                out += (i ? ", " : "") + m->entries[i].first + ": " + toString(m->entries[i].second);
            return out + "}";
        },
        [](const std::shared_ptr<NovaStack>& s) { return "stack" + joinItems(s->items); },
        [](const std::shared_ptr<NovaQueue>& q) {
            return "queue" + joinItems({q->items.begin() + q->head, q->items.end()});
        },
        [](const std::shared_ptr<NovaHeap>& h) { return "heap{size: " + std::to_string(h->items.size()) + "}"; },
        [](const std::shared_ptr<NovaLinkedList>& l) {
            std::vector<NovaValue> items;
            for (auto* n = l->head.get(); n; n = n->next.get()) items.push_back(n->value);
            return "linkedlist" + joinItems(items);
        },
    }, value);
}

bool isTruthy(const NovaValue& value) {
    return std::visit(Overload{
        [](std::nullptr_t) { return false; },
        [](bool b) { return b; },
        [](double d) { return d != 0.0; },
        [](const std::string& s) { return !s.empty(); },
        [](const std::shared_ptr<NovaBunch>& b) { return !b->items.empty(); },
        [](const std::shared_ptr<NovaMap>& m) { return !m->entries.empty(); },
        [](const std::shared_ptr<NovaStack>& s) { return !s->items.empty(); },
        [](const std::shared_ptr<NovaQueue>& q) { return q->size() > 0; },
        [](const std::shared_ptr<NovaHeap>& h) { return !h->items.empty(); },
        [](const std::shared_ptr<NovaLinkedList>& l) { return l->length > 0; },
    }, value);
}
