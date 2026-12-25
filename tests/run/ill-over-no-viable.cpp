// expect: ill-formed
// [over.match.viable]/4: neither function has an implicit conversion sequence for a const char*
int f(int) { return 1; }
int f(double) { return 2; }
int main() { return f("x"); }
