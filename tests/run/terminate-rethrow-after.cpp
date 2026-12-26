// expect: terminate
// [expr.throw]/3, [except.handle]/9: once its handler exits, the exception is no longer handled, so
// `throw;` invokes std::terminate.
void r() { throw; }
int main() { try { throw 1; } catch (int) { } r(); return 0; }
