// expect: exit 31
// [conv.ptr]/3 and the Itanium C++ ABI: the base class subobject of a polymorphic class whose base is
// not polymorphic is not at offset 0, so the derived-to-base conversion changes the address; a class
// derived from it shares its virtual table pointer; [class.prop]/2: not standard-layout
struct N { int n; char c; };
struct P : N { virtual int f() { return 3; } char y; };
struct Q : P { char z; };
int main() { Q q; P* p = &q; N* n = p; return ((void*)n != (void*)p) + 2 * ((void*)p == (void*)&q) + 4 * (sizeof(P) == 24) + 8 * (sizeof(Q) == 24) + 16 * (n == &q); }
