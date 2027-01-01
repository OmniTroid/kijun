// expect: exit 0
// [class.copy.assign]/12, /13 (S88): as union-copy-nested-lifetime.cpp for a union member of a class assigned memberwise: the union's
// assignment begins the lifetimes of the objects nested within it. Before S88 called undefined. Clang 21 and GCC 16 exit 0
struct S { int k; int m; };
union U { S s; int i; };
struct A { U u; int z; };
int main() { A a; a.u.s.k = 5; a.u.s.m = 6; a.z = 1; A b; b.u.s.k = 1; b.u.s.m = 2; b.z = 2; using I = int; b.u.s.k.~I(); b = a; return b.u.s.k - 5 + b.z - 1; }
