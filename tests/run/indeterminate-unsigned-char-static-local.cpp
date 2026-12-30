// expect: exit 0
// [basic.indet]/2: a block variable with static storage duration of unsigned char type initialized by an indeterminate value
// (of an object with dynamic storage duration, [basic.indet]/1) is initialized to an indeterminate value, no undefined behavior
unsigned char* p = new unsigned char;
int main() { static unsigned char s = *p; (void)s; delete p; return 0; }
