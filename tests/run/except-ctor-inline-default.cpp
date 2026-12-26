// expect: exit 3
// [except.ctor]/3: the implicitly defined default constructor of S (its default member initializers),
// in a declaration, a value-initialization of an aggregate member and a block variable with static storage
// duration ([stmt.dcl]/3): a's initialization completed, x's throws, so a is destroyed.
extern "C" int putchar(int);
struct T { char c; T(char c) : c(c) { putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
struct X { X() { throw 3; } };
struct S { T a = T('a'); X x; T b = T('b'); };
struct W { S s; };
int main() {
  try { S s; } catch (int e) { putchar('!'); }
  putchar('|');
  try { W w{}; } catch (int e) { putchar('!'); }
  putchar('|');
  try { static S st; } catch (int e) { putchar('!'); return e; }
  return 0;
}
