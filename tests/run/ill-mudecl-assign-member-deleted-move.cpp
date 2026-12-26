// expect: ill-formed
// [class.copy.assign]/7, [over.match.funcs.general]/9: for X's move assignment operator overload resolution
// for the xvalue member of class M selects M's deleted copy assignment operator (better than B's move
// assignment operator named by M's using-declarator), so it is defined as deleted and ignored, and x = X()
// selects X's deleted copy assignment operator
struct B { int v = 0; };
struct M : B { using B::operator=; M& operator=(const M&) = delete; };
struct X { M m; };
int main() { X a; a = X(); return 0; }
