// Probe of docs/UNCLEAR.md (S83). Run: clang++ -std=c++2c -pedantic-errors -O0 (and -O2) union-padding-zero-initialization.1.cpp -o a.out && ./a.out; echo $?
// (and g++). Observed 2027-01-01: clang 21.1.8 and GCC 16.2.0 exit 7 at -O0 and -O2, no sanitizer report (bytes 1 to 3 zero). kijun: a stop
// (pointer arithmetic through unsigned char*, CWG1701).
// union-padding-zero-initialization.1: the bytes of a union beyond its first member after value-initialization
union U { char c; int i; };
int main() {
  U u = U();
  unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(&u));
  return p[1] + p[2] + p[3] + 7;
}
