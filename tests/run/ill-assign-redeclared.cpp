// expect: ill-formed
// [class.mem.general]/8: an assignment operator is declared twice
struct S { int i; S& operator=(int); S& operator=(int); }; int main() { S a{1}; return a.i; }
