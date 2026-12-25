// expect: ill-formed
// [class.member.lookup]/6: the search for `T` in the scope of C has an invalid declaration set,
// the types designated differing, so its use as a type is ill-formed
struct A { typedef int T; };
struct B { typedef char T; };
struct C : A, B { T t; };
int main() { C c; return 0; }
