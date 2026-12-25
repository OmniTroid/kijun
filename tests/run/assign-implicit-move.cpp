// expect: exit 12
// [class.copy.assign]/4: a class that declares no copy constructor, copy assignment operator or
// destructor has an implicitly declared move assignment operator, chosen for an rvalue
// ([over.ics.rank]/3.2.3). /12: it assigns member by member; a member's class with a
// user-declared copy assignment operator has no move assignment operator, so its copy
// assignment operator is used for the xvalue. A class with a user-declared copy assignment
// operator has none, and `s = S{}` calls the copy assignment operator.
extern "C" int putchar(int);
struct M {
  int v;
  M& operator=(const M& o) { putchar('m'); v = o.v; return *this; }
};
struct X { M m; int k; };
X make(int v) { return X{{v}, v}; }
struct S {
  int v;
  S& operator=(const S& o) { putchar('s'); v = o.v; return *this; }
};
int main() {
  X x{{1}, 1};
  x = make(5);
  x = X{{3}, 3};
  S s{0};
  s = S{6};
  s = {6};
  putchar('\n');
  return x.m.v + x.k + s.v;
}
