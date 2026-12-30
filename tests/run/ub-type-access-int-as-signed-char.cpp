// expect: undefined
// [basic.lval]/11 (S70; before, the value 7 was read): [basic.lval]/11's third bullet names char, unsigned char and std::byte, not
// signed char, and signed char is not the type corresponding to int ([basic.fundamental]/2), so an int is not type-accessible
// through a glvalue of type signed char
int main() { int x = 7; return *static_cast<signed char*>(static_cast<void*>(&x)); }
