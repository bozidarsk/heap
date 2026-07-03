// assert does nothing in release configuration
#ifdef NDEBUG
#undef NDEBUG
#endif

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <assert.h>

#include "heap.h"

#define SIGNATURE 0x6ABCDEF7

typedef struct block_t block_t;
struct block_t
{
	struct block_t* prev;
	struct block_t* next;

	uintptr_t start;
	size_t size;
	bool isRoot;
}; // linked list of free blocks

typedef struct
{
	size_t size;
	uint32_t signature; // size[31:0]^SIGNATURE
	uint8_t data[0]; // user data follows
} data_t;

static block_t root; // first free block in the linked list, prev must always be NULL

void heap_initialize(void* start, size_t size)
{
	root.prev = NULL;
	root.next = NULL;
	root.start = (uintptr_t)start;
	root.size = size;
	root.isRoot = true;
}

void* heap_alloc(size_t size)
{
	if (size == 0 || size > SIZE_MAX - sizeof(data_t))
		return NULL;

	size_t chunkSize = sizeof(data_t) + size;
	data_t* result = NULL;

	for (block_t* block = &root; block != NULL; block = block->next)
	{
		if (block->size < chunkSize || (block->start + sizeof(data_t)) % size != 0)
			continue;

		if (block->size == chunkSize)
		{
			if (block->prev)
				block->prev->next = block->next;

			if (block->next)
				block->next->prev = block->prev;

			result = (data_t*)block->start;

			block->size -= chunkSize;
			block->start += chunkSize;

			if (!block->isRoot)
				heap_free(block);
		}
		else
		{
			result = (data_t*)block->start;

			block->size -= chunkSize;
			block->start += chunkSize;
		}

		break;
	}

	if (result)
	{
		result->size = size;
		result->signature = (uint32_t)(size & 0xffffffff) ^ SIGNATURE;

		return result->data;
	}

	return NULL;
}

void heap_free(void* ptr)
{
	data_t* data = (data_t*)((uintptr_t)ptr - sizeof(data_t));
	size_t chunkSize = sizeof(data_t) + data->size;

	assert((data->signature ^ SIGNATURE) == (uint32_t)(data->size & 0xffffffff)); // to check for corrupted memory

	for (block_t* block = &root; block != NULL; block = block->next)
	{
		assert(block->start != (uintptr_t)data);

		// find first free block that starts after data
		if (block->start < (uintptr_t)data)
			continue;

		bool touchesPrev = block->prev != NULL && block->prev->start + block->prev->size == (uintptr_t)data;
		bool touchesCurrent = (uintptr_t)data + chunkSize == block->start;

		if (touchesPrev && touchesCurrent)
		{
			// as it is the 'right' one and there is block->prev then block cannot be root (since root is the first node in the list, but block->prev may be root)
			assert(!block->isRoot);

			block->prev->size += chunkSize + block->size;
			block->prev->next = block->next;

			if (block->next)
				block->next->prev = block->prev;

			heap_free(block);
		}
		// extend forward previous block
		else if (touchesPrev)
		{
			block->prev->size += chunkSize;
		}
		// extend backwards current block
		else if (touchesCurrent)
		{
			block->size += chunkSize;
			block->start -= chunkSize;
		}
		else
		{
			block_t* newBlock = (block_t*)heap_alloc(sizeof(block_t));
			assert(newBlock != NULL);

			newBlock->size = chunkSize;
			newBlock->start = (uintptr_t)data;
			newBlock->isRoot = false;
			newBlock->prev = block->prev;
			newBlock->next = block;

			if (block->prev)
				block->prev->next = newBlock;

			block->prev = newBlock;
		}

		return;
	}
}
