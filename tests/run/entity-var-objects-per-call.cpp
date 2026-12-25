// expect: exit 77
// A variable with automatic storage duration is one entity, but each call of its function, and each
// execution of its block, creates an object of its own ([basic.stc.auto]/1, [stmt.dcl]/2,
// [intro.object]/1): the parameter and the local of a recursive function keep their values across
// the calls they make, and point to distinct objects; a local of a loop's body is initialized, and
// a class object constructed and destroyed, in each iteration ([stmt.dcl]/2, [stmt.jump]/2).
extern "C" int putchar(int);
struct T {
  T() { putchar('c'); }
  ~T() { putchar('d'); }
};
int depth(int n, const int* outerLocal, const int* outerParam) {
  int local = n * 10;
  if (outerLocal == &local || outerParam == &n) return -100;
  if (outerLocal && *outerLocal != local + 10) return -200;
  if (n == 0) return local;
  int r = depth(n - 1, &local, &n);
  putchar('0' + n);
  return r + local + n;
}
int loop() {
  int sum = 0;
  for (int i = 0; i < 3; i++) {
    int v = 0;
    T t;
    v += i;
    sum += v;
  }
  return sum;
}
int main() {
  int d = depth(3, nullptr, nullptr);
  putchar('\n');
  int s = loop();
  putchar('\n');
  return d + s + 8;
}
