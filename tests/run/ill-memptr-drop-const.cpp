// expect: ill-formed
// [conv.qual]: a conversion does not remove const
struct S { const int c; }; int main() { int S::* p = &S::c; return 0; }
