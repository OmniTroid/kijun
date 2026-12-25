// expect: ill-formed
// [class.access.general]/5: a private member type in the return type of a function that is not a member
class A { struct P { int p; }; }; A::P f() { return {1}; } int main() { return 0; }
