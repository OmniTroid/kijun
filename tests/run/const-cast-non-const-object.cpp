// expect: exit 6
// [dcl.type.cv]/4, note 3 of [dcl.type.cv]: a reference or pointer to const need not refer to a const object; a
// modification through the result of a const_cast of one that refers to a non-const object is defined
int main() {
  int x = 1;
  const int& r = x;
  const_cast<int&>(r) = 5;
  const int* p = &x;
  *const_cast<int*>(p) += 1;
  return x;
}
