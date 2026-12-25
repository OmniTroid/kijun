// expect: ill-formed
// [dcl.typedef]/3 (note), [basic.scope.scope]/6: a class defined with the name of a type alias
struct S { }; typedef S T; struct T { }; int main() { return 0; }
