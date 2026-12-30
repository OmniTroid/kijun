// expect: not in the reference yet
// [basic.lval]/11, [basic.types.general]/4 (S70; before, exit 257): an int read through a glvalue of type char, its representation
int main() { int x = 257; return *static_cast<char*>(static_cast<void*>(&x)) == 1 ? 0 : 1; }
