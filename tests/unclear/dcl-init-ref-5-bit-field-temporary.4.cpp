// [dcl.init.ref]/5, [class.bit]/3's note (S90; docs/UNCLEAR.md, CWG3139): an lvalue bit-field bound to a reference to const,
// the note's case, which /5.4's "T1 shall not be reference-related to T2" makes ill-formed by the letter since CWG2801.
// clang++ -std=c++2c -pedantic-errors -O0/-O2 (21.1.8): accepted, exit 2. g++ (16.2.0): accepted, exit 2.
struct S { int b : 3; };
int main() { S s{2}; const int& r = s.b; return r; }
