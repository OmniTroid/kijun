// expect: ill-formed
// [dcl.init.list]/3.7: a class with a private member is not an aggregate and has no constructor taking an int
class C { int x; }; int main() { C c = {1}; return 0; }
