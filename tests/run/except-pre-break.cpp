// expect: exit 454
// [except.pre]/3: break, return and continue transfer control out of a try block, each variable
// declared in it destroyed in the context that directly contains its declaration (the example's
// `goto lab`, labels being outside the subset).
extern "C" int putchar(int);
struct T { char c; T(char c) : c(c) { putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
int f(int k) {
  for (int i = 0; i < 3; i++) {
    try {
      T t1('1');
      try {
        T t2('2');
        if (k == 0) break;
        if (k == 1) return 5;
        if (k == 2) continue;
      } catch (...) { putchar('h'); }
    } catch (...) { putchar('H'); }
    putchar('.');
  }
  return 4;
}
int main() { int a = f(0); putchar('|'); int b = f(1); putchar('|'); int c = f(2); return a * 100 + b * 10 + c; }
