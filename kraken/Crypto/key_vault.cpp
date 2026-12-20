// Modified by Kraken contributors on 2026-12-20 to leave Sony's keys to the player and for Kraken's name.
#include "utils.h"
#include "aes.h"
#include "key_vault.h"
#include "player_keys.h"
#include "util/logs.hpp"

LOG_CHANNEL(key_vault_log, "KEY_VAULT");

SELF_KEY::SELF_KEY(u64 ver_start, u64 ver_end, u16 rev, u32 type, std::string_view e, std::string_view r, std::string_view pb, std::string_view pr, u32 ct)
{
	version_start = ver_start;
	version_end   = ver_end;
	revision      = rev;
	self_type     = type;
	hex_to_bytes(erk, e, 0);
	hex_to_bytes(riv, r, 0);
	hex_to_bytes(pub, pb, 0);
	hex_to_bytes(priv, pr, 0);
	curve_type = ct;
}

KeyVault::KeyVault()
{
	player_keys::load();
	std::memcpy(klicensee_key, NP_KLIC_FREE, sizeof(klicensee_key));
}

void KeyVault::LoadSelfLV0Keys()
{
	sk_LV0_arr = player_keys::self_keys(KEY_LV0);
}

void KeyVault::LoadSelfLDRKeys()
{
	sk_LDR_arr = player_keys::self_keys(KEY_LDR);
}

void KeyVault::LoadSelfLV1Keys()
{
	sk_LV1_arr = player_keys::self_keys(KEY_LV1);
}

void KeyVault::LoadSelfLV2Keys()
{
	sk_LV2_arr = player_keys::self_keys(KEY_LV2);
}

void KeyVault::LoadSelfISOKeys()
{
	sk_ISO_arr = player_keys::self_keys(KEY_ISO);
}

void KeyVault::LoadSelfAPPKeys()
{
	sk_APP_arr = player_keys::self_keys(KEY_APP);
}

void KeyVault::LoadSelfNPDRMKeys()
{
	sk_NPDRM_arr = player_keys::self_keys(KEY_NPDRM);
}

void KeyVault::LoadSelfUNK7Keys()
{
	sk_UNK7_arr = player_keys::self_keys(KEY_UNK7);
}

SELF_KEY KeyVault::GetSelfLV0Key() const
{
	if (sk_LV0_arr.empty())
		return SELF_KEY(0, 0, 0, 0, "", "", "", "", 0);

	return sk_LV0_arr[0];
}

SELF_KEY KeyVault::GetSelfLDRKey() const
{
	if (sk_LDR_arr.empty())
		return SELF_KEY(0, 0, 0, 0, "", "", "", "", 0);

	return sk_LDR_arr[0];
}

SELF_KEY KeyVault::GetSelfLV1Key(u64 version) const
{
	SELF_KEY key(0, 0, 0, 0, "", "", "", "", 0);

	for (uint i = 0; i < sk_LV1_arr.size(); i++)
	{
		if (version >= sk_LV1_arr[i].version_start && version <= sk_LV1_arr[i].version_end)
		{
			key = sk_LV1_arr[i];
			break;
		}
	}

	return key;
}

SELF_KEY KeyVault::GetSelfLV2Key(u64 version) const
{
	SELF_KEY key(0, 0, 0, 0, "", "", "", "", 0);

	for (uint i = 0; i < sk_LV2_arr.size(); i++)
	{
		if (version >= sk_LV2_arr[i].version_start && version <= sk_LV2_arr[i].version_end)
		{
			key = sk_LV2_arr[i];
			break;
		}
	}

	return key;
}

SELF_KEY KeyVault::GetSelfISOKey(u16 revision, u64 version) const
{
	SELF_KEY key(0, 0, 0, 0, "", "", "", "", 0);

	for (uint i = 0; i < sk_ISO_arr.size(); i++)
	{
		if ((version >= sk_ISO_arr[i].version_start && version <= sk_ISO_arr[i].version_end) && (sk_ISO_arr[i].revision == revision))
		{
			key = sk_ISO_arr[i];
			break;
		}
	}

	return key;
}

SELF_KEY KeyVault::GetSelfAPPKey(u16 revision) const
{
	SELF_KEY key(0, 0, 0, 0, "", "", "", "", 0);

	for (uint i = 0; i < sk_APP_arr.size(); i++)
	{
		if (sk_APP_arr[i].revision == revision)
		{
			key = sk_APP_arr[i];
			break;
		}
	}

	return key;
}

SELF_KEY KeyVault::GetSelfUNK7Key(u64 version) const
{
	SELF_KEY key(0, 0, 0, 0, "", "", "", "", 0);

	for (uint i = 0; i < sk_UNK7_arr.size(); i++)
	{
		if (version >= sk_UNK7_arr[i].version_start && version <= sk_UNK7_arr[i].version_end)
		{
			key = sk_UNK7_arr[i];
			break;
		}
	}

	return key;
}

SELF_KEY KeyVault::GetSelfNPDRMKey(u16 revision) const
{
	SELF_KEY key(0, 0, 0, 0, "", "", "", "", 0);

	for (uint i = 0; i < sk_NPDRM_arr.size(); i++)
	{
		if (sk_NPDRM_arr[i].revision == revision)
		{
			key = sk_NPDRM_arr[i];
			break;
		}
	}

	return key;
}

SELF_KEY KeyVault::FindSelfKey(u32 type, u16 revision, u64 version)
{
	// Empty key.
	SELF_KEY key(0, 0, 0, 0, "", "", "", "", 0);

	key_vault_log.trace("FindSelfKey: Type:0x%x, Revision:0x%x, Version:0x%x", type, revision, version);

	// Check SELF type.
	switch (type)
	{
	case KEY_LV0:
		LoadSelfLV0Keys();
		key = GetSelfLV0Key();
		break;
	case KEY_LV1:
		LoadSelfLV1Keys();
		key = GetSelfLV1Key(version);
		break;
	case KEY_LV2:
		LoadSelfLV2Keys();
		key = GetSelfLV2Key(version);
		break;
	case KEY_APP:
		LoadSelfAPPKeys();
		key = GetSelfAPPKey(revision);
		break;
	case KEY_ISO:
		LoadSelfISOKeys();
		key = GetSelfISOKey(revision, version);
		break;
	case KEY_LDR:
		LoadSelfLDRKeys();
		key = GetSelfLDRKey();
		break;
	case KEY_UNK7:
		LoadSelfUNK7Keys();
		key = GetSelfUNK7Key(version);
		break;
	case KEY_NPDRM:
		LoadSelfNPDRMKeys();
		key = GetSelfNPDRMKey(revision);
		break;
	default:
		break;
	}

	return key;
}

void KeyVault::SetKlicenseeKey(const u8* key)
{
	std::memcpy(klicensee_key, key, 0x10);
}

const u8* KeyVault::GetKlicenseeKey() const
{
	return klicensee_key;
}

void rap_to_rif(const unsigned char* rap, unsigned char* rif)
{
	int i;
	int round;
	aes_context aes;

	unsigned char key[0x10];
	unsigned char iv[0x10];
	memset(key, 0, 0x10);
	memset(iv, 0, 0x10);

	// Initial decrypt.
	aes_setkey_dec(&aes, RAP_KEY, 128);
	aes_crypt_cbc(&aes, AES_DECRYPT, 0x10, iv, rap, key);

	// rap2rifkey round.
	for (round = 0; round < 5; ++round)
	{
		for (i = 0; i < 16; ++i)
		{
			const int p = RAP_PBOX[i];
			key[p] ^= RAP_E1[p];
		}
		for (i = 15; i >= 1; --i)
		{
			const int p  = RAP_PBOX[i];
			const int pp = RAP_PBOX[i - 1];
			key[p] ^= key[pp];
		}
		int o = 0;
		for (i = 0; i < 16; ++i)
		{
			const int p             = RAP_PBOX[i];
			const unsigned char kc  = key[p] - o;
			const unsigned char ec2 = RAP_E2[p];
			if (o != 1 || kc != 0xFF)
			{
				o      = kc < ec2 ? 1 : 0;
				key[p] = kc - ec2;
			}
			else if (kc == 0xFF)
			{
				key[p] = kc - ec2;
			}
			else
			{
				key[p] = kc;
			}
		}
	}

	memcpy(rif, key, 0x10);
}
