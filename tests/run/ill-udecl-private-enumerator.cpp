// expect: ill-formed
// [namespace.udecl]/14: every declaration a using-declarator names shall be accessible; the enumerator
// of a private member enumeration is not, here ([class.access.general]/1)
class S {
  enum E { e = 4 };
};
using S::e;
int main() { return 0; }
