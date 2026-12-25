// expect: undefined: unsequenced modification and access of an object [intro.execution]/10
// [intro.execution]/10: an assignment to a class object unsequenced with a read of its member
struct S { int a; }; int main() { S s{1}, t{2}; return s.a + (s = t).a; }
