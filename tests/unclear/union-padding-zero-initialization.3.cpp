// Probe of docs/UNCLEAR.md (S83). Run as .1. Observed 2027-01-01: clang 21.1.8 and GCC 16.2.0 exit 7 at -O0 and -O2 (zero, where
// the letter leaves the bytes erroneous). kijun: a stop (pointer arithmetic through unsigned char*).
// union-padding-zero-initialization.3: the same after aggregate initialization from {} (no zero-initialization of the union)
union U { char c; int i; };
int main() {
  U u{};
  unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(&u));
  return p[1] + p[2] + p[3] + 7;
}
