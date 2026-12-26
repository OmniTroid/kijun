// expect: exit 0
// [stmt.dcl]/3: a block variable with static storage duration is dynamically initialized the first time
// control passes through its declaration, once, in the context of that execution (k's `x`); /4 and
// [basic.start.term]/1, /4: the constructed ones are destroyed after main, in the reverse order of
// their deemed construction, interleaved with the variables of namespace scope: h's s, initialized
// during g2's initialization, is destroyed after g2 and before g1; never's n, never initialized, is
// not destroyed; c, constant-initialized, is destroyed as if dynamically initialized when control
// first passes its declaration (MODEL.md 14 [I], as Clang and GCC do).
extern "C" int putchar(int);
struct S { char c; S(char x) : c(x) { putchar(c); } ~S() { putchar(c - 32); } };
struct C { char c; ~C() { putchar(c); } };
S g1('a');
int f() { static int n = 0; return ++n; }
S& h() { static S s('h'); return s; }
S g2((h(), 'b'));
int k(int x) { static int v = x * 2; return v; }
void never() { static S n('n'); }
void cst() { static C c = {'C'}; }
int main() {
  f(); f();
  S l('l');
  putchar('0' + f());
  putchar('0' + k(3)); putchar('0' + k(4));
  cst();
  h();
  if (f() == 0) never();
  return 0;
}
