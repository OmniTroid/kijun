// [cpp.concat]/3: result is not a valid preprocessing token
#define cat(a,b) a ## b
cat(+,/)
