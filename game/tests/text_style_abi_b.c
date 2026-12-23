#include "mui.h"
#include "ui_text.h"
#include "ui_widgets.h"
unsigned abi_b_optlist(void) { return (unsigned)sizeof(optlist); }
unsigned abi_b_style(void) { return (unsigned)sizeof(text_style); }
unsigned abi_b_mui(void) { return (unsigned)sizeof(mui_style); }
