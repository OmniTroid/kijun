// expect: ill-formed
// [dcl.pre]/13: a failed static_assert-declaration without a static_assert-message, in a block
int main() {
  static_assert(sizeof(int) == 3);
  return 0;
}
