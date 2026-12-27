// expect: exit 0
// [dcl.typedef]/4, [basic.link]/5: classes and enumerations defined in member typedef declarations, as
// members of their class with the access of their member-declaration ([class.access.general]/4); a member
// class of one named by its typedef-name, also defined outside it ([class.pre]/3), beside unnamed members
struct O {
  struct { int x; } m;
  typedef struct { int y; } NN;
  NN n;
  typedef enum { q0, q1 } QE;
  QE qe;
  typedef struct { struct In; int a; } WithIn;
private:
  typedef struct { int p; } Priv;
public:
  static int viaPriv(int v) { Priv pr{v}; return pr.p; }
};
struct O::WithIn::In { int z; };
int main() {
  O o{{1}, {2}, O::q1};
  O::NN n = o.n;
  O::WithIn::In in{5};
  O::WithIn w{6};
  if (o.m.x + n.y + o.qe + O::viaPriv(4) + in.z + w.a != 1 + 2 + 1 + 4 + 5 + 6) return 1;
  return sizeof(O::NN) == sizeof(int) ? 0 : 2;
}
