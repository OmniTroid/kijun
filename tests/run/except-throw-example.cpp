// expect: exit 101
// [except.throw]/1's example: `throw "Help!"` caught by a handler of type const char*, and an Overflow
// thrown by f caught by `Overflow&`; [except.throw]/2: the nearest handler with a matching type.
extern "C" int putchar(int);
class Overflow {
public:
    Overflow(char c, double, double) : c(c) {}
    char c;
};
void f(double x) {
    throw Overflow('+',x,3.45e107);
}
int g() {
  try {
    throw "Help!";
  } catch(const char* p) {
    putchar(p[0]);
    return p[1];
  }
}
int main() {
  int r = g();
  try {
    f(1.2);
  } catch(Overflow& oo) {
    putchar(oo.c);
    return r;
  }
  return 0;
}
