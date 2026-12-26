// expect: exit 0
// [except.handle]/3: an exception of a class of a namespace caught as N::E&, and as its base class of
// another namespace
extern "C" int putchar(int);
namespace Base { struct Error { int code; Error(int c) : code(c) { } }; }
namespace N {
  struct E : Base::Error { E(int c) : Base::Error(c) { } };
  void fail(int c) { throw E(c); }
}
int main() {
  try { N::fail(3); } catch (N::E& e) { if (e.code != 3) return 1; putchar('a'); }
  try { N::fail(4); } catch (const Base::Error& e) { if (e.code != 4) return 2; putchar('b'); }
  try { N::fail(5); } catch (Base::Error e) { if (e.code != 5) return 3; putchar('c'); }
  putchar('\n');
  return 0;
}
