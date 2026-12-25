section .data
	message db "hello from nasm!", 0
	
section .text
	global main
	extern puts
	
main:
	sub rsp, 40
	
	lea rcx, [rel message]
	call puts
	
	xor eax, eax
	
	add rsp, 40
	ret