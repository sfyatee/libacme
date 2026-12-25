</$objtype/mkfile

LIB=/$objtype/lib/libacme.a
OFILES=acme.$O
HFILES=acme.h

</sys/src/cmd/mksyslib

install:V:
	cp acme.h /sys/include/acme.h
	cp acme.2.man /sys/man/2/acme
