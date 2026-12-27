// expect: exit 10
// [expr.static.cast]/5, [dcl.init.ref]/5.3: static_cast<const B&> of a prvalue of a derived class binds to the base
// class subobject of the temporary; read at once it dies at the end of the full-expression, bound to a reference
// variable its complete object lives as long as the reference ([class.temporary]/6)
extern "C" int putchar(int);
struct B { int b; ~B() { putchar('b'); } };
struct D : B { int d; ~D() { putchar('d'); } };
int main() {
  int x = static_cast<const B&>(D{{4}, 5}).b;
  putchar('|');
  {
    const B& r = static_cast<const B&>(D{{6}, 7});
    putchar('|');
    x += r.b;
  }
  putchar('\n');
  return x;
}
