// Probe of docs/UNCLEAR.md's [expr.static.cast]/12 entry on members of unions that are not active (S84): v points to u, whose
// active member is i; static_cast<char*>(v). Run: clang++ / g++ -std=c++2c -pedantic-errors, -O0 and -O2, -fsanitize=address,undefined
// (asan-run). Observed 2027-01-01: clang 21.1.8 and GCC 16.2.0 exit 3 everywhere, no sanitizer report (a binary cannot tell a
// pointer to u from one to c). kijun (S84): exit 3 (tests/run/union-void-pointer-inactive-member.cpp); before S84 undefined.
#include <new>
union U { char c; int i; };
int main() {
  U u;
  u.i = 0x0103;
  void* v = &u;
  char* p = static_cast<char*>(v);
  return *p;   // (a) U's byte 0, 3; (b) a pointer to c, outside its lifetime: undefined
}
