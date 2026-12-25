// expect: ill-formed
// [class.access.general]/1: the anonymous union member is private, so are its members' names
class S { union { int a; }; }; int main() { S s; return s.a; }
