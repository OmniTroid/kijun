// Probe of docs/UNCLEAR.md (S60). Run: clang++ -std=c++2c -pedantic-errors class-base-init-14-variant-member.4.cpp && ./a.out; echo $?
// (and the same with g++); kijun: build/kijun run tests/unclear/class-base-init-14-variant-member.4.cpp
// Observed with clang version 21.1.8 and g++ (GCC) 16.2.0 on x86-64 Linux, 2026-12-30 (diagnostics' line numbers count without these six header lines):
// clang++: rejected: class-base-init-14-variant-member.4.cpp:4:23: error: attempt to use a deleted function
// g++: rejected: class-base-init-14-variant-member.4.cpp:4:29: error: use of deleted function ‘D::~D()’
// kijun: ill-formed: line 4: the destructor of the class is deleted 
// [class.base.init]/14 for the variant member a mem-initializer nominates, known to be initialized ([except.ctor]/3): its
// deleted destructor is potentially invoked under every reading.
struct D { ~D() = delete; };
union U { D d; int i; U() : d() {} ~U() {} };
int main() { U u; return 0; }
