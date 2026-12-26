// expect: exit 0
// [namespace.udecl]/3, [except.handle]/3: a member type of the base named in D by a using-declarator is
// thrown and caught as D::T
struct B { struct T { int v; }; };
struct D : B { using B::T; };
int main() {
  try {
    throw D::T{ 3 };
  } catch (D::T& t) {
    return t.v == 3 ? 0 : 1;
  }
  return 2;
}
