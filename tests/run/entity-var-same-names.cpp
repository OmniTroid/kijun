// expect: exit 56
// Static data members of one name in two classes, and a variable of namespace scope of that name, are
// three variables: their keys are member(P, n), member(Q, n) and named(global, n), whose target
// scopes differ ([basic.link]/8; [class.static.data]/3: the definition `int Q::n` is a member of Q).
// The initializer of a static data member's definition is in the scope of its class (note), where
// `n` names the member.
extern "C" int putchar(int);
int n = 1;
struct P {
  static int n;
  static int get() { return n; }
};
struct Q {
  static int n;
  int get() const { return n; }
};
int P::n = 20;
int Q::n = P::n + n + 30;
int k = n + 2;
int main() {
  putchar('0' + n);
  putchar('0' + k);
  putchar('\n');
  return n + P::get() + Q().get() - Q::n + Q::n + k - 18;
}
