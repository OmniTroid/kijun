// expect: exit 63
// [basic.scope.class]/1, [class.member.lookup]/3, [basic.scope.hiding], [class.mem.general]/10:
// member types hide types of enclosing scopes; a member function body sees member types declared
// after it; after a qualified declarator-id the class scope is searched
typedef int T;
struct A {
  typedef long T;              // hides ::T in the class scope
  enum { N = 3 };
  T get(T x) const;
  T twice() const { return get(N) * 2; }
  int later() const { U u = 2; return u; }   // U is declared after the function
  typedef int U;
  struct B { T b = N; };       // A::T
};
A::T A::get(T x) const { return x + N; }     // T and N in A's scope
int main() {
  int r = 0;
  A a;
  if (a.twice() == 12) r += 1;
  if (sizeof(A::T) == sizeof(long) && sizeof(T) == sizeof(int)) r += 2;
  A::B b;
  if (b.b == 3 && sizeof(b.b) == sizeof(long)) r += 4;
  { int T = 5; if (T == 5) r += 8; }         // a variable hides the typedef-name
  { typedef char T; T c = 'a'; if (sizeof c == 1) r += 16; }
  if (a.later() == 2) r += 32;
  return r;
}
