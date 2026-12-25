// expect: ill-formed
// [class.copy.ctor]/5: a constructor whose only parameter is its class by value
struct S { S(S) {} }; int main() { return 0; }
