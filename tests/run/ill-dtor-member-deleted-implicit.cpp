// expect: ill-formed
// [class.dtor]/7: the implicit destructor of X is deleted because that of its member is; the variable
// invokes it ([class.dtor]/14).
struct M { ~M() = delete; };
struct X { M m; };
int main() { X x; return 0; }
