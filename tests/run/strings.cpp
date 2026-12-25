// expect: exit 31
// [lex.string]: element types, concatenation, the terminating null
extern "C" { int putchar(int); }
int length(const char* s) { int n = 0; while (s[n]) n++; return n; }
int main() {
  int r = 0;
  if (length("abc" "def") == 6) r += 1;
  if (sizeof(u"ab") == 6 && sizeof(U"ab") == 12 && sizeof(L"ab") == 12) r += 2;
  if (sizeof(u8"é") == 3) r += 4;           // two UTF-8 code units and a null
  const char* p = "\x41\102C";
  if (p[0] == 'A' && p[1] == 'B' && p[2] == 'C' && p[3] == 0) r += 8;
  if ("\xff"[0] < 0) r += 16;                    // plain char is signed here
  putchar(p[0]); putchar(10);
  return r;
}
