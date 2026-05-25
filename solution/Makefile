CC := gcc
CFLAGS := -Wall -Wextra -Werror -pedantic -std=gnu18
LOGIN := sungkar
SUBMITPATH := ~cs537-1/handin/$(LOGIN)/
HOMEPATH := $(shell cd ..; pwd)
FILES := wsh wsh-dbg 

all: wsh wsh-dbg

wsh: wsh.c wsh.h
	@$(CC) $< $(CFLAGS) -O2 -o $@

wsh-dbg: wsh.c wsh.h
	@$(CC) wsh.c $(CFLAGS) -Og -ggdb -o $@

clean:
	@rm -rf $(FILES)

submit: clean
	@rm -rf $(SUBMITPATH)/p3
	@scp -r $(HOMEPATH) $(SUBMITPATH)
