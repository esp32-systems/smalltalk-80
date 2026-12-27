include ../../environment/system.make
APPNAME = smalltalk
#
#       The Xerox image and sources are not in git (their licence) : they are copied into
#       the PC's storage from the reference directory (documents/references.md).
#
XEROX = $(ROOTDIR)../../smalltalk-sources/xerox-image
STORAGE = $(ROOTDIR)runtime/storage
RUNDEPS = $(STORAGE)/VirtualImage $(STORAGE)/Smalltalk-80.sources $(STORAGE)/HostFiles.st
RUNARGS =

$(STORAGE)/%: $(XEROX)/%
	mkdir -p $(STORAGE)
	cp $< $@

$(STORAGE)/HostFiles.st: $(ROOTDIR)smalltalk/HostFiles.st
	mkdir -p $(STORAGE)
	cp $< $@
include $(BUILDENVDIR)board.make
