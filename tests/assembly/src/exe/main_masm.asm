EXTERN puts:PROC
PUBLIC main

.data
	message db "hello from masm!", 0
	
.code
main PROC
	sub rsp, 40
	
	lea rcx, message
	call puts
	
	xor eax, eax
	
	add rsp, 40
	ret
main ENDP

END