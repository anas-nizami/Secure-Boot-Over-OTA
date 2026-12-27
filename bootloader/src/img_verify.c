#include "img_verify.h"
#include <string.h>
#include <sha_256.h>
#include <img_header.h>
#include <pubkey.h>
#include <uECC.h>

verify_status verify_slot(uint32_t slot_base)
{
    const img_header_t *hdr = (const img_header_t *)(slot_base);
	const uint8_t *body     = (const uint8_t *)(slot_base + IMG_HEADER_SIZE);

    if(hdr->magic != IMG_MAGIC)
	{
		return VERIFICATION_MAGIC_FAILED; // Magic number mismatch, image is invalid
	}

	if (hdr->img_len == 0 || hdr->img_len > APP_SLOT_SIZE - IMG_HEADER_SIZE)
	{
		return VERIFICATION_IMAGE_LENGTH_FAILED; // Invalid image length
	}
    sha256_ctx ctx;
	uint8_t computed[32];

	sha256_init(&ctx);
	sha256_update(&ctx, (const uint8_t *)hdr, 16);      //magic, version, img_len, reserved
	sha256_update(&ctx, body, hdr->img_len);
	sha256_final(&ctx, computed);

    if (memcmp(computed, hdr->hash, 32) != 0)
	{
		return VERIFICATION_HASH_FAILED; // Hash mismatch, image is invalid
	}

	if (uECC_verify(g_pubkey, computed, 32, hdr->sig, uECC_secp256r1()) != 1)
	{
	    return VERIFICATION_SIGNATURE_FAILED; // Signature verification failed
	}

	uint32_t rollback_count = rollback_get_count();
	if (hdr->version < rollback_count)
	{
		return VERIFICATION_VERSION_FAILED; // Version is older than the rollback count
	}

	return VERIFICATION_SUCCESS;
}
