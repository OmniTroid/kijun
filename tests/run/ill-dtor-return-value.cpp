// expect: ill-formed
// [class.dtor]/5: a return statement in a destructor specifies no value
struct S { ~S() { return 1; } }; int main() { S s; return 0; }
