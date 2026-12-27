// expect: ill-formed
// [class.mem.general]/8: the constant-expression of a static_assert-declaration is not a complete-class context;
// a member declared after it is not found ([basic.lookup.unqual]/1)
struct T {
  static_assert(b == 2);
  static const int b = 2;
};
int main() { return 0; }
