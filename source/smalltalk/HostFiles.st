'HostFiles.st : files on the host''s storage (an SD card, or a directory on the PC), for the
Smalltalk-80 VM in /aux/systems/waiting/smalltalk. HostFile, HostFilePage and HostFileDirectory are
subclasses of the image''s File, FilePage and FileDirectory, on the VM''s primitives 150-159
(documents/primitives.md, Files). A file is a host file, by name, in the top directory, read
and written in pages of 512 bytes. As on the Alto, the last page of a file is never full : a
file of n bytes has n // 512 + 1 pages.

Filed in once (documents/hardware.md, Files), then kept by a snapshot. The last chunk makes
Disk a HostFileDirectory and opens the sources and changes files.

21st December 2026, Paul Robson (paul@robsons.org.uk) and claude.ai.'!

File subclass: #HostFile
	instanceVariableNames: ''
	classVariableNames: ''
	poolDictionaries: ''
	category: 'Files-Host'!

FilePage subclass: #HostFilePage
	instanceVariableNames: 'pageNumber size'
	classVariableNames: ''
	poolDictionaries: ''
	category: 'Files-Host'!

FileDirectory subclass: #HostFileDirectory
	instanceVariableNames: 'index'
	classVariableNames: ''
	poolDictionaries: ''
	category: 'Files-Host'!

!HostFile methodsFor: 'primitives'!
primRead: name page: n into: bytes
	"Read page n (of 512 bytes) of the file into bytes ; answer how many were read."
	<primitive: 152>
	^self error: 'can''t read ', name!
primSize: name
	"Answer the file's size in bytes, or nil if there is no such file."
	<primitive: 151>
	^nil!
primSnapshotName: name
	"The next snapshot is written to the file name."
	<primitive: 159>
	^self error: 'bad snapshot file name'!
primTruncate: name size: bytes
	"Cut the file to its first bytes."
	<primitive: 154>
	^self error: 'can''t shorten ', name!
primWrite: name page: n from: bytes size: count
	"Write count bytes of bytes as page n of the file."
	<primitive: 153>
	^self error: 'can''t write ', name! !

!HostFile methodsFor: 'file accessing'!
beSnapshotFile
	self primSnapshotName: fileName!
characterSize
	^(self primSize: fileName) isNil ifTrue: [0] ifFalse: [self primSize: fileName]!
close!
doCommand: command page: aFilePage error: errorString
	^aFilePage!
endFile: aFilePage
	"Make the file end with aFilePage (all of it if it is nil)."
	| next |
	aFilePage isNil ifTrue:
		[self primTruncate: fileName size: 0.
		lastPageNumber _ 1.
		^nil].
	next _ self write: aFilePage.
	self primTruncate: fileName size: aFilePage pageNumber - 1 * 512 + aFilePage size.
	lastPageNumber _ next pageNumber.
	^next!
errorString: anInteger
	^'host file error ', anInteger printString!
findLastPageNumber
	^lastPageNumber _ self characterSize // 512 + 1!
pageClass
	^HostFilePage!
read: aFilePage
	"Read aFilePage ; nil if it is past the end of the file."
	| n |
	n _ aFilePage pageNumber.
	n > self size ifTrue: [^nil].
	n < 1
		ifTrue: [aFilePage size: 0]
		ifFalse: [aFilePage size: (self primRead: fileName page: n into: aFilePage page)].
	^aFilePage!
release!
write: aFilePage
	"Write aFilePage. A full last page is followed by an empty one, which is answered."
	| n next |
	n _ aFilePage pageNumber.
	n < 1 ifTrue: [^aFilePage].
	self primWrite: fileName page: n from: aFilePage page size: aFilePage size.
	n > self size ifTrue: [lastPageNumber _ n].
	(n = lastPageNumber and: [aFilePage isFull]) ifFalse: [^aFilePage].
	lastPageNumber _ n + 1.
	next _ self initPageNumber: n + 1.
	next size: 0.
	^next! !

!HostFilePage methodsFor: 'accessing'!
address
	^nil!
address: anInteger!
pageNumber
	^pageNumber!
pageNumber: anInteger
	pageNumber _ anInteger!
reinitialize
	super reinitialize.
	pageNumber isNil ifTrue: [pageNumber _ 0]!
serialNumber: aSerialNumber!
size
	^size isNil ifTrue: [0] ifFalse: [size]!
size: anInteger
	size _ anInteger! !

!HostFileDirectory methodsFor: 'primitives'!
primCreate: name
	<primitive: 155>
	^self error: 'can''t create ', name!
primDelete: name
	<primitive: 156>
	^self error: 'can''t delete ', name!
primNameAt: n
	"The name of the n'th file in the directory, or nil."
	<primitive: 150>
	^nil!
primRename: oldName to: newName
	<primitive: 157>
	^self error: 'can''t rename ', oldName! !

!HostFileDirectory methodsFor: 'file accessing'!
addNew: aFile
	self primCreate: aFile fileName.
	aFile directory: self.
	^aFile!
allocate: aFilePage after: address
	^aFilePage!
allocateSN: aFile!
checkName: aFileName fixErrors: aBoolean
	(aFileName includes: $/) ifTrue:
		[aBoolean ifFalse: [^self error: 'no directories : ', aFileName].
		^(aFileName copyReplaceAll: '/' with: '-')].
	^super checkName: aFileName fixErrors: aBoolean!
deallocate: aFilePage!
fileClass
	^HostFile!
flush!
freePages
	^100000!
next
	| name |
	index _ index + 1.
	name _ self primNameAt: index.
	name isNil ifTrue: [^nil].
	^self initFileName: name!
removeOld: aFile
	self primDelete: aFile fileName.
	^aFile!
rename: aFile newName: newName
	(self includesKey: newName) ifTrue: [^self error: newName, ' already exists'].
	self primRename: aFile fileName to: newName.
	aFile fileName: newName!
reset
	index _ 0! !

!HostFileDirectory class methodsFor: 'saving'!
primSavePrefix
	"The name to save as, for the system menu (without '.im')."
	<primitive: 160>
	^'snapshot'! !

"Use them : the storage is Disk, with the sources and the changes."
Disk _ HostFileDirectory new setDirectory: nil directoryName: 'storage'.
Disk open.
SourceFiles _ Array new: 2.
SourceFiles at: 1 put: (FileStream oldFileNamed: 'Smalltalk-80.sources').
SourceFiles at: 2 put: (FileStream fileNamed: 'Smalltalk-80.changes').
(SourceFiles at: 1) readOnly.
"The system menu's save (Print Screen, S) : the VM signals SaveRequests, and this
process saves the image as Smalltalk's own save does."
Smalltalk at: #SaveRequests put: Semaphore new.
[[true] whileTrue:
	[(Smalltalk at: #SaveRequests) wait.
	 Smalltalk snapshotAs: HostFileDirectory primSavePrefix thenQuit: false]]
		forkAt: Processor userInterruptPriority.
Transcript cr; show: 'Host files installed : Disk, SourceFiles'; cr!
