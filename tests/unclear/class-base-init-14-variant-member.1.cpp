// Probe of docs/UNCLEAR.md (S60). Run: clang++ -std=c++2c -pedantic-errors class-base-init-14-variant-member.1.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/class-base-init-14-variant-member.1.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: accepted; exit 1, output ''
// g++: accepted; exit 1, output ''
// kijun: exit 1 
// [class.base.init]/14: the destructor of each potentially constructed subobject, so by the letter of every variant member,
// is potentially invoked by a non-delegating constructor; here `d`, which the constructor does not initialize.
struct D { ~D() = delete; };
union U { D d; int i; U() : i(1) {} ~U() {} };
int main() { U u; return u.i; }
