// expect: exit 1
// [class.default.ctor]/2, [class.dtor]/7 (S60): likewise for an anonymous union member of a class, whose destructor is not
// deleted, nor the class's
struct D { ~D() = delete; };
struct X { union { D d; int i; }; };
int main() { X x; x.i = 1; return x.i; }
