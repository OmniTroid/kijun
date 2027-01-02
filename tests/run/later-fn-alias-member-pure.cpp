// expect: not in the reference yet: line 5: a member function declared through a typedef-name of function type with a virt-specifier, a pure-specifier or an initializer is not in the reference yet
// [class.mem.general]/1, [class.abstract]/2 (S93): a pure virtual member function declared through a typedef-name of
// function type
typedef int F(int);
struct B { virtual F f = 0; };
struct D : B { int f(int x) override { return x; } };
int main() { D d; return d.f(0); }
