// expect: ill-formed
// [lex.fcon]/4: a literal out of range; in the dialects its value is an infinity
int main() { double d = 1e999; float f = 1e39f; return (d > 1e308) + 2 * (f > 3e38f) + 4 * (d == d * 2) + 8 * (-d < -1e308); }
