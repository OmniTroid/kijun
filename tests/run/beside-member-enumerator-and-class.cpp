// expect: exit 10
// [basic.scope.scope]/4: an enumerator and a member class of its name, in either order (before S31: not in
// the reference yet); `S::x` finds the enumerator
struct S { enum { x = 3 }; struct x { int v; }; };
struct T { struct y { int v; }; enum { y = 4 }; };
int main() { struct S::x s{1}; struct T::y t{2}; return (int)S::x + (int)T::y + s.v + t.v; }
