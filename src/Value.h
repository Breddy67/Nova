#pragma once
// Runtime values. A NovaValue is a tagged union: scalars are stored inline,
// containers are reference types (shared_ptr), so two variables can point at
// the same bunch, like Python lists.
#include <memory>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

struct NovaBunch;
struct NovaMap;
struct NovaStack;
struct NovaQueue;
struct NovaHeap;
struct NovaLinkedList;

using NovaValue = std::variant<std::nullptr_t, bool, double, std::string,
                               std::shared_ptr<NovaBunch>, std::shared_ptr<NovaMap>,
                               std::shared_ptr<NovaStack>, std::shared_ptr<NovaQueue>,
                               std::shared_ptr<NovaHeap>, std::shared_ptr<NovaLinkedList>>;

struct NovaBunch { std::vector<NovaValue> items; };   // dynamic array
struct NovaStack { std::vector<NovaValue> items; };   // back of the vector is the top

// Dictionary that keeps insertion order (like Python 3.7+ dicts):
// `index` maps a key to its slot in `entries`.
struct NovaMap {
    std::vector<std::pair<std::string, NovaValue>> entries;
    std::unordered_map<std::string, size_t> index;

    void set(const std::string& key, const NovaValue& value) {
        auto it = index.find(key);
        if (it != index.end()) { entries[it->second].second = value; return; }
        index[key] = entries.size();
        entries.emplace_back(key, value);
    }
    const NovaValue& get(const std::string& key) const {
        auto it = index.find(key);
        if (it == index.end()) throw std::runtime_error("Key not found: " + key);
        return entries[it->second].second;
    }
};

// FIFO queue on a vector: dequeue advances `head` (O(1)); the consumed prefix
// is erased once it is more than half the buffer. Each erase moves at most as many
// items as were dequeued since the last one, so dequeue stays amortized O(1).
struct NovaQueue {
    std::vector<NovaValue> items;
    size_t head = 0;

    size_t size() const { return items.size() - head; }
    void enqueue(const NovaValue& v) { items.push_back(v); }
    const NovaValue& front() const {
        if (size() == 0) throw std::runtime_error("Queue is empty");
        return items[head];
    }
    NovaValue dequeue() {
        NovaValue v = front();
        if (++head * 2 > items.size()) {
            items.erase(items.begin(), items.begin() + head);
            head = 0;
        }
        return v;
    }
};

// Binary min-heap of numbers stored in an array: children of i are 2i+1 and 2i+2.
struct NovaHeap {
    std::vector<double> items;

    void push(double v) {
        items.push_back(v);
        for (size_t i = items.size() - 1; i > 0;) {   // sift up
            size_t parent = (i - 1) / 2;
            if (items[parent] <= items[i]) break;
            std::swap(items[parent], items[i]);
            i = parent;
        }
    }
    double top() const {
        if (items.empty()) throw std::runtime_error("Heap is empty");
        return items[0];
    }
    double pop() {
        double result = top();
        items[0] = items.back();
        items.pop_back();
        for (size_t i = 0;;) {                          // sift down
            size_t smallest = i, l = 2 * i + 1, r = 2 * i + 2;
            if (l < items.size() && items[l] < items[smallest]) smallest = l;
            if (r < items.size() && items[r] < items[smallest]) smallest = r;
            if (smallest == i) break;
            std::swap(items[i], items[smallest]);
            i = smallest;
        }
        return result;
    }
};

// Doubly linked list. `next` owns the following node; `prev` is a plain
// back-pointer, so there are no shared_ptr cycles and nothing leaks.
struct NovaLinkedList {
    struct Node {
        NovaValue value;
        std::unique_ptr<Node> next;
        Node* prev = nullptr;
    };
    std::unique_ptr<Node> head;
    Node* tail = nullptr;
    size_t length = 0;

    ~NovaLinkedList() { while (head) head = std::move(head->next); }  // iterative: no deep recursion

    void push_front(const NovaValue& v) {
        auto node = std::make_unique<Node>(Node{v, std::move(head), nullptr});
        if (node->next) node->next->prev = node.get(); else tail = node.get();
        head = std::move(node);
        ++length;
    }
    void push_back(const NovaValue& v) {
        if (!tail) { push_front(v); return; }
        tail->next = std::make_unique<Node>(Node{v, nullptr, tail});
        tail = tail->next.get();
        ++length;
    }
    NovaValue pop_front() {
        if (!head) throw std::runtime_error("List is empty");
        NovaValue v = head->value;
        head = std::move(head->next);
        if (head) head->prev = nullptr; else tail = nullptr;
        --length;
        return v;
    }
    NovaValue pop_back() {
        if (!tail) throw std::runtime_error("List is empty");
        if (tail == head.get()) return pop_front();
        NovaValue v = tail->value;
        tail = tail->prev;
        tail->next.reset();
        --length;
        return v;
    }
    const NovaValue& at(size_t idx) const {
        if (idx >= length) throw std::runtime_error("Linked list index out of bounds");
        Node* n = head.get();
        while (idx--) n = n->next.get();
        return n->value;
    }
};

// Helpers shared by the compiler, VM and builtins (defined in Value.cpp).
std::string typeName(const NovaValue& v);     // "number", "bunch", ...
std::string toString(const NovaValue& v);     // what print() shows
bool isTruthy(const NovaValue& v);
