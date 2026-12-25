// expect: exit 127
// [class.derived.general]/2: a base-specifier names a nested class, a qualified name or a
// typedef-name; [class.member.lookup]/4 in nested classes and out-of-class definitions;
// [class.pre]/2: the injected-class-name of a base class is a member of the derived class
struct Outer {
  struct Base {
    int v = 3;
    typedef int T;
  protected:
    int hidden() const { return 40; }
  };
  struct Mid : Base {
    T get() const;
    int peek() const { return hidden() + v; }
  };
  struct In : private Mid {
    int all() const { Base b; Mid::Base c; return b.v + c.v + Base::v + peek(); }
  };
  int k = 1;
};
Outer::Mid::T Outer::Mid::get() const { return v + 1; }    // names of the class and its bases
typedef Outer::Base Alias;
struct Top : Alias { int w = v * 2; };
struct Q : Outer::Mid { int q() const { return get() + Mid::get(); } };
int main() {
  int r = 0;
  Outer::Mid m;
  if (m.get() == 4 && m.peek() == 43) r += 1;
  Outer::In in;
  if (in.all() == 52) r += 2;
  Top t;
  if (t.w == 6 && t.v == 3) r += 4;
  Q q;
  if (q.q() == 8 && q.Outer::Base::v == 3 && q.Outer::Mid::Base::v == 3) r += 8;
  Top::T x = 5;
  Q::Base::T y = 6;
  if (x + y == 11) r += 16;
  Top::Base b;
  if (b.v == 3 && sizeof(Top) == 8) r += 32;
  Outer o;
  if (o.k == 1) r += 64;
  return r;
}
