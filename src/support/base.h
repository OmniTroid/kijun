#pragma once
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using u8 = uint8_t;
using u32 = uint32_t;
using u64 = uint64_t;

[[noreturn]] inline void die(const char* msg) {
  fprintf(stderr, "fatal: %s\n", msg);
  exit(3);
}

// A view of bytes that this object does not own.
struct Str {
  const char* p = nullptr;
  u32 n = 0;

  Str() = default;
  Str(const char* p_, u32 n_) : p(p_), n(n_) {}
  Str(const char* z) : p(z), n(static_cast<u32>(strlen(z))) {}

  char operator[](u32 i) const { return p[i]; }
  bool operator==(Str o) const { return n == o.n && memcmp(p, o.p, n) == 0; }
};

// Growable array of trivially copyable elements.
template <class T>
struct Vec {
  T* p = nullptr;
  u32 n = 0;
  u32 cap = 0;

  void push(const T& v) {
    if (n == cap) {
      cap = cap ? cap * 2 : 16;
      p = static_cast<T*>(realloc(p, sizeof(T) * cap));
      if (!p) die("out of memory");
    }
    p[n++] = v;
  }
  T& operator[](u32 i) { return p[i]; }
  const T& operator[](u32 i) const { return p[i]; }
};

inline u64 hashBytes(const char* p, u32 n) {
  u64 h = 1469598103934665603ull;  // FNV-1a
  for (u32 i = 0; i < n; i++) h = (h ^ static_cast<u8>(p[i])) * 1099511628211ull;
  return h;
}

// Open-addressing map from byte strings to trivially copyable values. Keys are not
// copied: they must outlive the map. Erased entries stay as tombstones.
template <class V>
struct StrMap {
  struct Slot {
    Str key;
    V value;
    u8 state;  // 0 empty, 1 used, 2 erased
  };
  Slot* slots = nullptr;
  u32 cap = 0;
  u32 used = 0;  // used + erased

  Slot* probe(Str key) const {
    if (!cap) return nullptr;
    u32 i = static_cast<u32>(hashBytes(key.p, key.n)) & (cap - 1);
    Slot* firstFree = nullptr;
    for (;;) {
      Slot& s = slots[i];
      if (s.state == 0) return firstFree ? firstFree : &s;
      if (s.state == 1 && s.key == key) return &s;
      if (s.state == 2 && !firstFree) firstFree = &s;
      i = (i + 1) & (cap - 1);
    }
  }
  V* find(Str key) const {
    Slot* s = probe(key);
    return s && s->state == 1 ? &s->value : nullptr;
  }
  void grow() {
    u32 oldCap = cap;
    Slot* old = slots;
    cap = cap ? cap * 2 : 64;
    slots = static_cast<Slot*>(calloc(cap, sizeof(Slot)));
    if (!slots) die("out of memory");
    used = 0;
    for (u32 i = 0; i < oldCap; i++)
      if (old[i].state == 1) put(old[i].key, old[i].value);
    free(old);
  }
  void put(Str key, const V& value) {
    if ((used + 1) * 2 > cap) grow();
    Slot* s = probe(key);
    if (s->state != 1) {
      if (s->state == 0) used++;
      s->key = key;
      s->state = 1;
    }
    s->value = value;
  }
  void erase(Str key) {
    Slot* s = probe(key);
    if (s && s->state == 1) s->state = 2;
  }
};

// Bump allocator for bytes that live as long as the translation unit.
struct Arena {
  struct Block {
    Block* next;
    u32 used, cap;
  };
  Block* head = nullptr;

  char* alloc(u32 n) {
    if (!head || head->used + n > head->cap) {
      u32 cap = n > (1u << 16) ? n : (1u << 16);
      Block* b = static_cast<Block*>(malloc(sizeof(Block) + cap));
      if (!b) die("out of memory");
      b->next = head;
      b->used = 0;
      b->cap = cap;
      head = b;
    }
    char* r = reinterpret_cast<char*>(head + 1) + head->used;
    head->used += n;
    return r;
  }
  Str copy(const char* p, u32 n) {
    char* d = alloc(n);
    memcpy(d, p, n);
    return Str(d, n);
  }
};
