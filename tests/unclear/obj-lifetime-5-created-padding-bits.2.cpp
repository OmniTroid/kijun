// Probe of docs/UNCLEAR.md's [obj.lifetime]/5, [bit.cast]/3 entry (S84): a U whose anonymous union no member of which is active is
// created over bytes {3, 0, 0, 0}; byte 0 of U read. Same commands. Observed 2027-01-01: clang 21.1.8 and GCC 16.2.0 exit 10
// everywhere, no sanitizer report. kijun: exit 10.
#include <new>
struct U { union { char c; int i; }; };
int main() {
  alignas(U) unsigned char buf[4] = {3, 0, 0, 0};
  U* q = static_cast<U*>(operator new(sizeof(U), &buf));
  char* cp = &q->c; unsigned char* p = static_cast<unsigned char*>(static_cast<void*>(q));
  return *p + 7 + (cp != nullptr ? 0 : 1);
}
