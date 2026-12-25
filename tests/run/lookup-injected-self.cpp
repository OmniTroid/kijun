// expect: exit 18
// [class.pre]/2: the injected-class-name is found in member function bodies and member declarations;
// a local variable hides it ([basic.scope.hiding]/1)
struct S {
  int v = 3;
  S* self = this;
  S next() { S s; s.v = v + 1; return s; }
  int g() { int S = 10; return S + v; }
};
int main() { S s; return s.next().v + s.g() + (s.self == &s); }
