// expect: exit 0
// [over.over]/1, /2, /5 (S92): the address of an overload set resolved by the target type: an object initialized, the left
// side of an assignment, a return value, an explicit type conversion, a parameter of an overloaded call, a reference bound
int f(int) { return 1; }
int f(long) { return 2; }
int use(int (*)(int)) { return 10; }
int use(char) { return 20; }
int use2(long (*)(int)) { return 30; }
int use2(int (*)(long)) { return 40; }
int (*p)(long) = f;
int main() {
  int (*q)(int);
  q = f;
  int (&r)(long) = f;
  int (*c)(int) = static_cast<int (*)(int)>(&f);
  int (*d)(long) = (int (*)(long))f;
  return p(0) + q(0) + r(0) + c(0) + d(0) + use(f) + use(&f) + use2(f) == 2 + 1 + 2 + 1 + 2 + 10 + 10 + 40 ? 0 : 1;
}
