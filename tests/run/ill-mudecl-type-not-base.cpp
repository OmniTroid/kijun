// expect: ill-formed
// [namespace.udecl]/3: a member type of a class that is not a base class of the current class is not an
// enumerator
struct C { typedef int T; };
struct D {
  using C::T;
};
int main() { return 0; }
