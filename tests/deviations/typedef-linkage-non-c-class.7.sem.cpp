// expect: ill-formed
// [dcl.typedef]/5: a base class
struct B { int b; };
typedef struct : B { int a; } X;
int main() { X x{{1}, 1}; return x.a + x.b - 2; }
