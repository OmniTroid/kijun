// expect: ill-formed
// [expr.call]/15, [expr.type]/2: no assignment operator of `S` assigns a prvalue of type `const S`; was
// accepted before S39
struct S { int a; };
typedef const S CS;
CS g() { return S{2}; }
int main() { S t{1}; g() = t; return 0; }
