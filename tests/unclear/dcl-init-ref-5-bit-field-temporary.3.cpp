// [dcl.init.ref]/5.3, /5.4, [class.bit]/3 (S90; docs/UNCLEAR.md, CWG3139): a bit-field of a class prvalue (an xvalue after the
// temporary materialization) bound to an rvalue reference and a reference to const.
// clang++ -std=c++2c -pedantic-errors -O0/-O2 (21.1.8): accepted, exit 6. g++ (16.2.0): accepted, exit 6.
struct S { int b : 3; };
int main() { int&& r = S{3}.b; const int& c = S{3}.b; return r + c; }
