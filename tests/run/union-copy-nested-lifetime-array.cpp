// expect: exit 0
// [class.copy.assign]/13 (S88): the same for an element of an array member of the active member, and an array of unions in a class
// (each union's objects begin their lifetimes). Before S88 called undefined. Clang 21 and GCC 16 exit 0
struct S { int k[2]; };
union U { S s; int i; };
struct A { U u[2]; };
int main() { A a; a.u[1].s.k[0] = 5; a.u[1].s.k[1] = 6; a.u[0].i = 1; A b; b.u[0].i = 0; b.u[1].s.k[0] = 1; b.u[1].s.k[1] = 2; using I = int; b.u[1].s.k[1].~I(); b = a; return b.u[1].s.k[1] - 6 + b.u[0].i - 1; }
