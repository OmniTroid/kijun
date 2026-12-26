// expect: exit 1
// [except.ctor]/3: an array element's constructor throws during default-initialization of the array
// ([dcl.init.general]): the elements constructed before it are destroyed, the last first.
extern "C" int putchar(int);
int n = 0;
struct T { char c; T() : c('0' + n++) { if (c == '3') throw 1; putchar('+'); putchar(c); } ~T() { putchar('-'); putchar(c); } };
int main() { try { T a[5]; } catch (int e) { putchar('!'); return e; } return 0; }
