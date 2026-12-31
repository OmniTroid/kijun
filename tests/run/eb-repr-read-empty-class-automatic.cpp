// expect: erroneous: use of an erroneous value of unsigned char type [basic.indet]/2
// [basic.indet]/1 (S81): the byte of an automatic object of an empty class is padding whose value is erroneous; it is carried
// through the unsigned char return value and erroneous at its conversion to int. Clang 21 -O0 returns 189.
struct E { };
static unsigned char rd(const void* p) { return *static_cast<const unsigned char*>(p); }
int main() { E e; return rd(&e); }
