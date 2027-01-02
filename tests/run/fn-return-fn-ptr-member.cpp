// expect: exit 5
// [dcl.fct]/1, [class.mfct] (S93): a non-static member function returning a pointer to function, whose body reads a
// member
int g(int x) { return x + 1; }
struct S { int k = 3; int (*h())(int) { return k > 0 ? g : nullptr; } };
int main() { S s; return s.h()(4); }
