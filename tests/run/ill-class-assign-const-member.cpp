// expect: ill-formed
// [class.copy.assign]/7: a const member makes the copy assignment operator deleted
struct S { const int c; }; int main() { S a{1}, b{2}; a = b; return a.c; }
