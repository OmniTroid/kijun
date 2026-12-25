// expect: ill-formed
// [over.match.ctor]/1: default-initialization in the context of copy-list-initialization selects an explicit constructor
struct S { explicit S() {} }; int main() { S s = {}; return 0; }
