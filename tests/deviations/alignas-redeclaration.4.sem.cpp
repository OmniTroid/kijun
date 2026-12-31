// expect: ill-formed
// [dcl.align]/6: and defined with another alignment
struct S { alignas(16) static int v; };
alignas(32) int S::v = 1;
int main() { return S::v - 1; }
