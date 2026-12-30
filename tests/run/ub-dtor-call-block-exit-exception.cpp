// expect: undefined: an object of a class with a non-trivial destructor whose lifetime an explicit destructor call ended is destroyed again [class.dtor]/18, [basic.life]/11
// [basic.life]/11 (S61): "This is true even if the block is exited with an exception"
extern "C" int putchar(int);
struct S { ~S() { putchar('s'); } };
int main() {
  try { S s; s.~S(); throw 1; } catch (int) { return 1; }
  return 0;
}
