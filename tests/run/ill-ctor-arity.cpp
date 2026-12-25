// expect: ill-formed
// [over.match.viable]/2: no constructor takes three arguments
struct S { S(int, int) {} }; int main() { S s(1, 2, 3); return 0; }
