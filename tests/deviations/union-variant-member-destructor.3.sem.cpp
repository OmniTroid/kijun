// expect: exit 3
// [class.dtor]/8, [class.union.general]/5 (S60): a union member of a class with a trivial default constructor and trivial
// assignment but a user-provided destructor; the union's implicit destructor is trivial, and the assignment creates the member
extern "C" int putchar(int);
struct T { int v; ~T() { putchar('~'); } };
union U { T t; int i; };
int main() { U u; u.t = T{3}; return u.t.v; }
