// expect: exit 3
// [expr.const.cast]/4, /7: an lvalue of type const int* to int*& casts away constness, a pointer to const int* to a
// pointer to int* dropping a const at the second level; in C-style notation a const_cast, as const_cast<int*&>
int main() {
  int i = 3;
  const int* cp = &i;
  int*& r = (int*&)cp;
  int*& s = const_cast<int*&>(cp);
  return &r == &s ? *r : 0;
}
