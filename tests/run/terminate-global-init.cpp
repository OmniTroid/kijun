// expect: terminate
// [basic.start.dynamic]/8: the initialization of a non-block variable with static storage duration exits
// via an exception: std::terminate, before main.
int f() { throw 1; }
int x = f();
int main() { try { return x; } catch (...) { return 3; } }
