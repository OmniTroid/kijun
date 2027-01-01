// expect: ill-formed: line 7: the member function 'f' is deleted
// [dcl.fct.def.delete]/2: a call of a deleted member function with an unevaluated-string (S86)
struct S {
  void f() = delete("use g");
  void g() {}
};
int main() { S s; s.f(); }
