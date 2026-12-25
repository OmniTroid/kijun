// expect: not in the reference yet
// [except.pre]: a try-block and a throw-expression
int main() { try { throw 3; } catch (int e) { return e; } }
