// expect: exit 16
// A variable of block scope hides a variable of namespace scope and one of an enclosing block
// ([basic.scope.hiding]/1, [basic.lookup.unqual]/1): each declaration is its own variable, keyed by
// its declaration, having no linkage ([basic.link]/7); so are the locals of one name of two functions.
extern "C" int putchar(int);
int x = 1;
int f() {
  int x = 2;
  {
    int x = 3;
    putchar('0' + x);
  }
  putchar('0' + x);
  return x;
}
int g() {
  int x = 4;
  putchar('0' + x);
  return x;
}
int main() {
  putchar('0' + x);
  int r = f();
  r += g();
  {
    int x = 9;
    r += x;
  }
  putchar('0' + x);
  putchar('\n');
  return r + x;
}
