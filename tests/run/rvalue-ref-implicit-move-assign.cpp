// expect: exit 6
// [class.copy.assign]/4, [over.match.oper] (S90): an xvalue of class type assigned by the implicit move assignment operator,
// or by a user-provided copy assignment operator, and copied by the implicit copy constructor (MODEL.md 14's [I])
struct S { int v; };
struct T { int v; T& operator=(const T& o) { v = o.v + 1; return *this; } };
int main() {
  S a{1}, b{2};
  a = static_cast<S&&>(b);
  T c{1}, d{2};
  c = static_cast<T&&>(d);
  S e = static_cast<S&&>(a);
  return a.v + c.v + e.v - 1;
}
