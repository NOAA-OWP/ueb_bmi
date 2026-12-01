prefix=${pcfiledir}/@UEB_PC_TO_PREFIX@
libdir=${prefix}/@CMAKE_INSTALL_LIBDIR@
includedir=${prefix}/@CMAKE_INSTALL_INCLUDEDIR@

Name: UEBCXX
Description: @PROJECT_DESCRIPTION@
Version: @PROJECT_VERSION@
Libs: -L${libdir} -lbmiuebcxx
Cflags: -I${includedir}/ueb@UEB_PC_DEFINES@
