section .data
	message db "hello from nasm!", 0
	
section .text
	global main
	extern puts
	
main:
	sub rsp, 8
	
	lea rdi, [rel message]
	call puts wrt ..plt
	
	xor eax, eax
	
	add rsp, 8
	ret