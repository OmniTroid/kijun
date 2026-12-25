// expect: exit 21
// [over.match.ctor]/1 with [over.ics.rank]/3.2.6: of two copy constructors, `X(X&)` binds a
// non-const lvalue with the less cv-qualified reference; a const object can only bind `const X&`.
struct X {
  int k;
  X() : k(0) {}
  X(X&) : k(1) {}
  X(const X&) : k(2) {}
};
int main() {
  X a;
  const X b;
  X c = a;
  X d(b);
  return c.k + d.k * 10;
}
