#include "error.h"
#include "parser.h"
int main(void) {
    ErrorCode result = parser_run();
    return (int)result;
}
