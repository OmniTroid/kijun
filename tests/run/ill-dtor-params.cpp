// expect: ill-formed
// [class.dtor]/1: a destructor has no parameters
struct S { ~S(int) {} }; int main() { return 0; }
