#include "ui_text.h"
#include "mui.h"
#include "ui_widgets.h"
unsigned abi_a_optlist(void) { return (unsigned)sizeof(optlist); }
unsigned abi_a_style(void) { return (unsigned)sizeof(text_style); }
unsigned abi_a_mui(void) { return (unsigned)sizeof(mui_style); }
