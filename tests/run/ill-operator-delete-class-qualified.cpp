// expect: ill-formed
// [class.qual]/1, [class.free] (S67): a class that declares no deallocation function has no member named operator delete
struct S { int v; };
int main() { void* p = operator new(4); S::operator delete(p); return 0; }
