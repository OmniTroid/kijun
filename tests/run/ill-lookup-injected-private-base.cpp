// expect: ill-formed
// [class.access.base]/5 (the example in its note): the injected-class-name of a private indirect base
// is found as a member, and is inaccessible
struct A { };
struct B : private A { };
struct C : B { A* p; };
int main() { return 0; }
