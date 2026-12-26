// expect: ill-formed
// [except.handle]/5: a `...` handler is the last handler of its try block.
int main() { try { } catch (...) { } catch (int) { } return 0; }
