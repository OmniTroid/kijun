// expect: exit 34
// [dcl.fct.default]/2 (example): point(1, 2), point(1) and point() are point(1, 2), point(1, 4) and
// point(3, 4); [over.match.viable]/2: with default arguments for the missing parameters a function
// with more parameters is viable
int point(int x = 3, int y = 4) { return x * 10 + y; }
int main() { return point(1, 2) - 12 + point(1) - 14 + point(); }
