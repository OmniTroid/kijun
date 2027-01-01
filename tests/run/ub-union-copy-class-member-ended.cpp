// expect: undefined: access to an object after an explicit destructor call or a pseudo-destructor call ended its lifetime [basic.life]/8
// [class.copy.assign]/12, [basic.life]/8 (S88): the memberwise assignment of a class assigns its scalar member `z` by the built-in
// assignment operator, an access to an object whose lifetime a pseudo-destructor call ended; only objects within a union subobject
// begin their lifetimes ([class.copy.assign]/13, `beginNested`)
struct S { int k; };
union U { S s; int i; };
struct A { U u; int z; };
int main() { A a; a.u.s.k = 5; a.z = 1; A b; b.u.s.k = 1; b.z = 2; using I = int; b.z.~I(); b = a; return b.z; }
