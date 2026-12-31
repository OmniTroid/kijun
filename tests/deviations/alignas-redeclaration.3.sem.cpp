// expect: ill-formed
// [dcl.align]/6: a static data member declared in its class with an alignment-specifier, defined without one
struct S { alignas(16) static int v; };
int S::v = 1;
int main() { return S::v - 1; }
