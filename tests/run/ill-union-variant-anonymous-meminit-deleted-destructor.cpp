// expect: ill-formed
// [class.base.init]/14, [except.ctor]/3 (S60): the same for a variant member of an anonymous union member
struct D { ~D() = delete; };
struct X { union { D d; int i; }; X() : d() {} ~X() {} };
int main() { X x; return 0; }
