// expect: exit 9
// [basic.scope.scope]/4: a member function and a member class of its name, in either order; `s.x()`
// calls the function, `struct S::x` names the class
struct S { int x() { return 1; } struct x { int v; }; };
struct T { struct y { int v; }; int y() { return 3; } };
int main() { S s; T t; struct S::x a{2}; struct T::y b{3}; return s.x() + t.y() + a.v + b.v; }
