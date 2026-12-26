// expect: exit 10
// [basic.scope.scope]/4: a static data member and a member class of its name, in either order
struct S { static int x; struct x { int v; }; };
struct T { struct y { int v; }; static int y; };
int S::x = 3;
int T::y = 4;
int main() { struct S::x s{1}; struct T::y t{2}; return S::x + T::y + s.v + t.v; }
