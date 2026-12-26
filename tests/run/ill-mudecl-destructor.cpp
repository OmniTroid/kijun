// expect: ill-formed
// [namespace.udecl]/4 (note), [class.dtor]: a destructor has no name, so a using-declarator cannot name
// the destructor of a base class
struct B { };
struct D : B {
  using B::~B;
};
int main() { return 0; }
