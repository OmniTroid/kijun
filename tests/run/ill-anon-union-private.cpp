// expect: ill-formed
// [class.union.anon]/1: the members of an anonymous union are public
struct S { union { private: int a; }; }; int main() { return 0; }
