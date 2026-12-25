// expect: exit 125
// [dcl.link], [lex.string], [expr.sizeof]
extern "C" int putchar(int);
void print(const char* s) { while (*s) putchar(*s++); }
void number(int n) { if (n >= 10) number(n / 10); putchar('0' + n % 10); }
int main() {
  print("Hello, world\n");
  for (int i = 1; i <= 3; i++) { number(i * i * 37); putchar(' '); }
  putchar('\n');
  return sizeof("abc") + "xyz"[1];
}
