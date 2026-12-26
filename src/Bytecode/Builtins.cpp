#include "Builtins.h"
#include <algorithm>
#include <cmath>

namespace {
using Args = std::vector<NovaValue>;

// Typed access to an argument; the VM prefixes the error with the builtin's name.
template <class T> const T& as(const NovaValue& v, const char* type) {
    if (auto* p = std::get_if<T>(&v)) return *p;
    throw std::runtime_error(std::string("expected ") + type + ", got " + typeName(v));
}
NovaBunch& bunchArg(const NovaValue& v) { return *as<std::shared_ptr<NovaBunch>>(v, "bunch"); }
NovaMap& mapArg(const NovaValue& v) { return *as<std::shared_ptr<NovaMap>>(v, "map"); }
NovaStack& stackArg(const NovaValue& v) { return *as<std::shared_ptr<NovaStack>>(v, "stack"); }
NovaQueue& queueArg(const NovaValue& v) { return *as<std::shared_ptr<NovaQueue>>(v, "queue"); }
NovaHeap& heapArg(const NovaValue& v) { return *as<std::shared_ptr<NovaHeap>>(v, "heap"); }
NovaLinkedList& listArg(const NovaValue& v) { return *as<std::shared_ptr<NovaLinkedList>>(v, "linkedlist"); }
double numArg(const NovaValue& v) { return as<double>(v, "number"); }
const std::string& strArg(const NovaValue& v) { return as<std::string>(v, "string"); }

// Clamping before the cast avoids undefined behaviour for huge values: an index then
// fails the bounds check, and a slice bound clamps like Python. NaN fails the floor test.
long toInteger(const NovaValue& v) {
    double d = numArg(v);
    if (d != std::floor(d)) throw std::runtime_error("index must be a whole number");   // also rejects NaN
    return static_cast<long>(std::clamp(d, -2e9, 2e9));   // huge values: index -> out of bounds, slice -> clamped
}

// Python-style index: -1 is the last item.
size_t checkedIndex(const NovaValue& v, size_t size) {
    long i = toInteger(v);
    if (i < 0) i += static_cast<long>(size);
    if (i < 0 || i >= static_cast<long>(size)) throw std::runtime_error("index out of bounds");
    return static_cast<size_t>(i);
}

NovaValue pop(std::vector<NovaValue>& items, const char* what) {
    if (items.empty()) throw std::runtime_error(std::string(what) + " is empty");
    NovaValue v = items.back();
    items.pop_back();
    return v;
}

}  // namespace

NovaValue indexValue(const NovaValue& object, const NovaValue& index) {
    if (auto* b = std::get_if<std::shared_ptr<NovaBunch>>(&object))
        return (*b)->items[checkedIndex(index, (*b)->items.size())];
    if (auto* s = std::get_if<std::string>(&object))
        return std::string(1, (*s)[checkedIndex(index, s->size())]);
    throw std::runtime_error("cannot index a " + typeName(object));
}

NovaValue sliceValue(const NovaValue& object, const NovaValue& startV, const NovaValue& endV, const NovaValue& stepV) {
    const auto* bunch = std::get_if<std::shared_ptr<NovaBunch>>(&object);
    const auto* str = std::get_if<std::string>(&object);
    if (!bunch && !str) throw std::runtime_error("cannot slice a " + typeName(object));
    long len = static_cast<long>(bunch ? (*bunch)->items.size() : str->size());
    long step = std::holds_alternative<std::nullptr_t>(stepV) ? 1 : toInteger(stepV);
    if (step == 0) throw std::runtime_error("slice step cannot be zero");

    // Missing bounds default to the whole sequence in the direction of `step`;
    // negative bounds count from the end; then clamp, exactly like Python.
    auto bound = [&](const NovaValue& v, long fallback, long lo, long hi) {
        if (std::holds_alternative<std::nullptr_t>(v)) return fallback;
        long i = toInteger(v);
        if (i < 0) i += len;
        return std::clamp(i, lo, hi);
    };
    long start = step > 0 ? bound(startV, 0, 0, len) : bound(startV, len - 1, -1, len - 1);
    long end = step > 0 ? bound(endV, len, 0, len) : bound(endV, -1, -1, len - 1);

    auto out = std::make_shared<NovaBunch>();
    std::string outStr;
    for (long i = start; step > 0 ? i < end : i > end; i += step) {
        if (bunch) out->items.push_back((*bunch)->items[i]);
        else outStr += (*str)[i];
    }
    if (bunch) return out;
    return outStr;
}

const std::vector<Builtin>& builtins() {
    static const std::vector<Builtin> table = {
        // bunch (dynamic array)
        {"bunch", -1, [](Args& a) -> NovaValue { auto b = std::make_shared<NovaBunch>(); b->items = a; return b; }},
        {"bunch_push", 2, [](Args& a) { bunchArg(a[0]).items.push_back(a[1]); return a[0]; }},
        {"bunch_pop", 1, [](Args& a) { return pop(bunchArg(a[0]).items, "bunch"); }},
        {"bunch_get", 2, [](Args& a) { bunchArg(a[0]); return indexValue(a[0], a[1]); }},   // bunchArg only type-checks
        {"bunch_set", 3, [](Args& a) {
             auto& items = bunchArg(a[0]).items;
             items[checkedIndex(a[1], items.size())] = a[2];
             return a[0];
         }},
        {"bunch_size", 1, [](Args& a) -> NovaValue { return double(bunchArg(a[0]).items.size()); }},
        {"bunch_empty", 1, [](Args& a) -> NovaValue { return bunchArg(a[0]).items.empty(); }},
        // map (insertion-ordered dictionary with string keys)
        {"map", 0, [](Args&) -> NovaValue { return std::make_shared<NovaMap>(); }},
        {"map_set", 3, [](Args& a) { mapArg(a[0]).set(strArg(a[1]), a[2]); return a[0]; }},
        {"map_get", 2, [](Args& a) { return mapArg(a[0]).get(strArg(a[1])); }},
        {"map_has", 2, [](Args& a) -> NovaValue { return mapArg(a[0]).index.count(strArg(a[1])) > 0; }},
        {"map_size", 1, [](Args& a) -> NovaValue { return double(mapArg(a[0]).entries.size()); }},
        {"map_keys", 1, [](Args& a) -> NovaValue {
             auto keys = std::make_shared<NovaBunch>();
             for (auto& entry : mapArg(a[0]).entries) keys->items.push_back(entry.first);
             return keys;
         }},
        // stack (LIFO)
        {"stack", -1, [](Args& a) -> NovaValue { auto s = std::make_shared<NovaStack>(); s->items = a; return s; }},
        {"stack_push", 2, [](Args& a) { stackArg(a[0]).items.push_back(a[1]); return a[0]; }},
        {"stack_pop", 1, [](Args& a) { return pop(stackArg(a[0]).items, "stack"); }},
        {"stack_top", 1, [](Args& a) {
             auto& items = stackArg(a[0]).items;
             if (items.empty()) throw std::runtime_error("stack is empty");
             return items.back();
         }},
        {"stack_size", 1, [](Args& a) -> NovaValue { return double(stackArg(a[0]).items.size()); }},
        {"stack_empty", 1, [](Args& a) -> NovaValue { return stackArg(a[0]).items.empty(); }},
        // queue (FIFO)
        {"queue", -1, [](Args& a) -> NovaValue { auto q = std::make_shared<NovaQueue>(); q->items = a; return q; }},
        {"queue_enqueue", 2, [](Args& a) { queueArg(a[0]).enqueue(a[1]); return a[0]; }},
        {"queue_dequeue", 1, [](Args& a) { return queueArg(a[0]).dequeue(); }},
        {"queue_front", 1, [](Args& a) { return queueArg(a[0]).front(); }},
        {"queue_size", 1, [](Args& a) -> NovaValue { return double(queueArg(a[0]).size()); }},
        {"queue_empty", 1, [](Args& a) -> NovaValue { return queueArg(a[0]).size() == 0; }},
        // heap (min-heap of numbers)
        {"heap", -1, [](Args& a) -> NovaValue {
             auto h = std::make_shared<NovaHeap>();
             for (auto& v : a) h->push(numArg(v));
             return h;
         }},
        {"heap_push", 2, [](Args& a) { heapArg(a[0]).push(numArg(a[1])); return a[0]; }},
        {"heap_pop", 1, [](Args& a) -> NovaValue { return heapArg(a[0]).pop(); }},
        {"heap_top", 1, [](Args& a) -> NovaValue { return heapArg(a[0]).top(); }},
        {"heap_size", 1, [](Args& a) -> NovaValue { return double(heapArg(a[0]).items.size()); }},
        {"heap_empty", 1, [](Args& a) -> NovaValue { return heapArg(a[0]).items.empty(); }},
        // linkedlist (doubly linked)
        {"linkedlist", -1, [](Args& a) -> NovaValue {
             auto l = std::make_shared<NovaLinkedList>();
             for (auto& v : a) l->push_back(v);
             return l;
         }},
        {"ll_push_front", 2, [](Args& a) { listArg(a[0]).push_front(a[1]); return a[0]; }},
        {"ll_push_back", 2, [](Args& a) { listArg(a[0]).push_back(a[1]); return a[0]; }},
        {"ll_pop_front", 1, [](Args& a) { return listArg(a[0]).pop_front(); }},
        {"ll_pop_back", 1, [](Args& a) { return listArg(a[0]).pop_back(); }},
        {"ll_get", 2, [](Args& a) {
             auto& l = listArg(a[0]);
             return l.at(checkedIndex(a[1], l.length));
         }},
        {"ll_size", 1, [](Args& a) -> NovaValue { return double(listArg(a[0]).length); }},
        {"ll_empty", 1, [](Args& a) -> NovaValue { return listArg(a[0]).length == 0; }},
        // string (strings are values, so string_set returns a new string and the
        // compiler stores it back into the variable that was passed)
        {"string_size", 1, [](Args& a) -> NovaValue { return double(strArg(a[0]).size()); }},
        {"string_get", 2, [](Args& a) { strArg(a[0]); return indexValue(a[0], a[1]); }},
        {"string_set", 3, [](Args& a) -> NovaValue {
             std::string s = strArg(a[0]);
             const std::string& c = strArg(a[2]);
             if (c.size() != 1) throw std::runtime_error("expected a single character");
             s[checkedIndex(a[1], s.size())] = c[0];
             return s;
         }, true},
    };
    return table;
}

int findBuiltin(const std::string& name) {
    const auto& table = builtins();
    for (size_t i = 0; i < table.size(); ++i)
        if (name == table[i].name) return static_cast<int>(i);
    return -1;
}
