// expect: ill-formed
// [class.copy.assign]/7: overload resolution for X's member of class M selects M's deleted copy assignment
// operator (an exact match, better than B's named by M's using-declarator), so X's defaulted copy assignment
// operator is defined as deleted
struct B { int v = 0; };
struct M : B { using B::operator=; M& operator=(const M&) = delete; };
struct X { M m; };
int main() { X a, b; a = b; return 0; }
