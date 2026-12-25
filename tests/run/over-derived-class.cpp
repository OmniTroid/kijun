// expect: exit 22
// [over.ics.rank]/4.4: conversion of C to B beats conversion of C to A, for an argument copied into
// a parameter of class type ([over.best.ics.general]/7) and for a reference bound to a base class
// subobject ([over.ics.ref]/1)
struct A { int a; };
struct B : A { int b; };
struct C : B { int c; };
int f(A) { return 1; }
int f(B) { return 2; }
int g(const A&) { return 10; }
int g(const B&) { return 20; }
int main() {
  C c{};
  return f(c) + g(c);
}
