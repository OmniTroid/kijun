// [dcl.init.ref]/5.3, /5.4, [class.bit]/3 (S90; docs/UNCLEAR.md, CWG3139): an xvalue bit-field bound to an rvalue reference.
// By the letter /5.3 excludes bit-fields and /5.4 forbids the reference-related type: ill-formed; kijun binds a temporary.
// clang++ -std=c++2c -pedantic-errors -O0/-O2 (21.1.8): accepted, exit 2. g++ (16.2.0): accepted, exit 2.
struct S { int b : 3; };
int main() { S s{2}; int&& r = static_cast<S&&>(s).b; return r; }
