/* freesce crtend.s -- constructor/destructor list terminators. */
	.section .ctors,"aw"
	.align	2
	.globl	__freesce_ctor_list_end__
	.type	__freesce_ctor_list_end__, @object
__freesce_ctor_list_end__:
	.word	0

	.section .dtors,"aw"
	.align	2
	.globl	__freesce_dtor_list_end__
	.type	__freesce_dtor_list_end__, @object
__freesce_dtor_list_end__:
	.word	0
