// Probe of docs/UNCLEAR.md (S83). Run as .1. Observed 2027-01-01: clang 21.1.8 and GCC 16.2.0 exit 7 at -O0 and -O2; kijun exit 7
// (tests/run/repr-read-padding-meminit-union-value-init.cpp).
// union-padding-zero-initialization.2: byte 0 of a union whose first member is of an empty class, value-initialized by a
// mem-initializer (tests/run/repr-read-padding-meminit-union-value-init.cpp)
struct E { };
union U { E e; int i; };
struct T { U u; T() : u() {} };
int main() {
  T t;
  unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(&t.u));
  return *p + 7;
}
