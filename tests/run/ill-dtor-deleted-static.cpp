// expect: ill-formed
// [class.dtor]/14, [basic.start.term]/1: an object with static storage duration is destroyed at
// termination, in the context of its construction.
struct X { ~X() = delete; };
X x;
int main() { return 0; }
