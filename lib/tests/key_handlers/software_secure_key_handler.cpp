/**
 * \file software_secure_key_handler.cpp
 *
 * \author angel.castillo
 * \date   Oct 10, 2024
 *
 * \section LICENSE
 *
 * Copyright 2024 Biglup Labs
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

/* INCLUDES ******************************************************************/

#include "../allocators_helpers.h"
#include "../src/allocators.h"

#include <cardano/crypto/bip32_private_key.h>
#include <cardano/crypto/crc32.h>
#include <cardano/key_handlers/secure_key_handler_impl.h>
#include <cardano/key_handlers/software_secure_key_handler.h>

#include <cardano/key_handlers/cip_1852_constants.h>
#include <cardano/key_handlers/derivation_path.h>
#include <cardano/object.h>
#include <gmock/gmock.h>

/* CONSTANTS  ****************************************************************/

static const char* ED25519_NOR_PUBLIC_KEY_HEX  = "bbdafd1393fffa82352b9792e7e8ff66fa05877a79a2486965e28049380c2cac";
static const char* ED25519_NOR_PRIVATE_KEY_HEX = "f04462421183d227bbc0fa60799ef338169c05eed7aa6aac19bc4db20557df51";
static const char* ED25519_PUBLIC_KEY_HEX      = "07473467683e6a30a13d471a68641f311a14e2b37a38ea592e5d6efc2b446bce";
static const char* ED25519_PRIVATE_KEY_HEX     = "f04462421183d227bbc0fa60799ef338169c05eed7aa6aac19bc4db20557df51e154255decce80ae4ab8a61af6abde05e7fbc049861cc040a7afe4fb0a875899";
static const char* PASSWORD                    = "password";
static const char* ENTROPY_BYTES               = "387183ffe785d467ab662c01acbcf79400e2430dde6c9aee74cf0602de0d82e8";
static const char* EXTENDED_ACCOUNT_0_PUB_KEY  = "1b39889a420374e41917cf420d88a84d9b40d7eeef533ac37f323076c5f7106a15ef170481a5c4333be2b4cf498525512ac4a3427e1a0e9c9f42cfcb42ba6deb";
static const char* TX_CBOR                     = "84a40081825820f6dd880fb30480aa43117c73bfd09442ba30de5644c3ec1a91d9232fbe715aab000182a20058390071213dc119131f48f54d62e339053388d9d84faedecba9d8722ad2cad9debf34071615fc6452dfc743a4963f6bec68e488001c7384942c13011b0000000253c8e4f6a300581d702ed2631dbb277c84334453c5c437b86325d371f0835a28b910a91a6e011a001e848002820058209d7fee57d1dbb9b000b2a133256af0f2c83ffe638df523b2d1c13d405356d8ae021a0002fb050b582088e4779d217d10398a705530f9fb2af53ffac20aef6e75e85c26e93a00877556a10481d8799fd8799f40ffd8799fa1d8799fd8799fd87980d8799fd8799f581c71213dc119131f48f54d62e339053388d9d84faedecba9d8722ad2caffd8799fd8799fd8799f581cd9debf34071615fc6452dfc743a4963f6bec68e488001c7384942c13ffffffffffd8799f4040ffff1a001e8480a0a000ffd87c9f9fd8799fd8799fd8799fd87980d8799fd8799f581caa47de0ab3b7f0b1d8d196406b6af1b0d88cd46168c49ca0557b4f70ffd8799fd8799fd8799f581cd4b8fc88aec1d1c2f43ca5587898d88da20ef73964b8cf6f8f08ddfbffffffffffd8799fd87980d8799fd8799f581caa47de0ab3b7f0b1d8d196406b6af1b0d88cd46168c49ca0557b4f70ffd8799fd8799fd8799f581cd4b8fc88aec1d1c2f43ca5587898d88da20ef73964b8cf6f8f08ddfbffffffffffd8799f4040ffd87a9f1a00989680ffffd87c9f9fd8799fd87a9fd8799f4752656c65617365d8799fd87980d8799fd8799f581caa47de0ab3b7f0b1d8d196406b6af1b0d88cd46168c49ca0557b4f70ffd8799fd8799fd8799f581cd4b8fc88aec1d1c2f43ca5587898d88da20ef73964b8cf6f8f08ddfbffffffffffff9fd8799f0101ffffffd87c9f9fd8799fd87b9fd9050280ffd87980ffff1b000001884e1fb1c0d87980ffffff1b000001884e1fb1c0d87980ffffff1b000001884e1fb1c0d87980fffff5f6";
static const char* VK_WITNESS_KEY_0            = "07473467683e6a30a13d471a68641f311a14e2b37a38ea592e5d6efc2b446bce";
static const char* VK_WITNESS_SIGNATURE_0      = "5f9f725da55e2a89e725f2c147512c0508956aae6a99cb2f3150c73c812c7373f57311dcee14cb02ad1ab7b1940aecc5bbf0769a9b77aafb996393b08d48830b";
static const char* VK_WITNESS_KEY_2            = "48f090d48246134d6307267451fcefbe4cd9df1530b9ac9a267e3e8cf28b6c61";
static const char* VK_WITNESS_SIGNATURE_2      = "9219b195082d71a1b6b9109862a6a053dc8b5342d3a31cc9067330c8f83824a92803a5fe39087fb8c73c746c6e278e98be24b1ddc0c1408c7d5a02776a7e3f07";
static const char* VK_WITNESS_KEY_3            = "a1765a8230536886e0fd7c6053d5e1d2ea9b22aaf72ffd7f35fe0aaf05c64466";
static const char* VK_WITNESS_SIGNATURE_3      = "ec8810c47be72d720643ca4bda73cc99f3fc6d61398b089aa6264c70347e593af0fa95739bfc6ec693b83d8e97ec837159248b63781a57edfec5ec2090853e06";
static const char* VK_WITNESS_KEY_4            = "9158f62358e9184caa207f017f2f74ec274de18a18c1de0ea83fed4f232ced71";
static const char* VK_WITNESS_SIGNATURE_4      = "008378f19cf610423daf39c1645a1281c77630eaf049d34ecfcb9a3c358905f11290a25dc871a493482e6c4f11c4fa7d67102031260d89ca8981c89a064a3107";
static const char* VK_WITNESS_SIGNATURES[]     = {
  VK_WITNESS_SIGNATURE_0,
  VK_WITNESS_SIGNATURE_2,
  VK_WITNESS_SIGNATURE_3,
  VK_WITNESS_SIGNATURE_4
};

static const char* VK_WITNESS_KEYS[] = {
  VK_WITNESS_KEY_0,
  VK_WITNESS_KEY_2,
  VK_WITNESS_KEY_3,
  VK_WITNESS_KEY_4
};

static const char* SERIALIZED_BIP32_KEY_HANDLER = "0a0a0a0a01010000005c97db5e09b3a4919ec75ed1126056241a1e5278731c2e0b01bea0a5f42c22db4131e0a4bbe75633677eb0e60e2ecd3520178f85c7e0d4be77a449087fe9674ee52f946b07c1b56d228c496ec0d36dd44212ba8af0f6eed1a82194dd69f479c603";

static const char* SUB_TX_CBOR                    = "83a200d90102818258200000000000000000000000000000000000000000000000000000000000000000000180a0f6";
static const char* SUB_TX_ID                      = "36b3d193b4da918d96d97d5a6a4cf857b7855bdda9a297b63c94ef0b86b3edef";
static const char* SUB_TX_BODY_CBOR               = "a200d90102818258200000000000000000000000000000000000000000000000000000000000000000000180";
static const char* NON_CANONICAL_SUB_TX_CBOR      = "83a201800081825820000000000000000000000000000000000000000000000000000000000000000000a0f6";
static const char* NON_CANONICAL_SUB_TX_ID        = "4f263f08c7088114791db8af7a5cb3342e8881bac857c0c1a48f5edcc44fdaad";
static const char* NON_CANONICAL_SUB_TX_BODY_CBOR = "a201800081825820000000000000000000000000000000000000000000000000000000000000000000";
static const char* WRONG_PASSWORD                 = "wrong password";

static const char* ED25519_NOR_VKEY_WITNESS_SET_CBOR = "d9010281825820bbdafd1393fffa82352b9792e7e8ff66fa05877a79a2486965e28049380c2cac584086576c12e53d8721801580fbfe6c72b814c43069f3aa200fc0c28acd78b80ed0b4b3a8cac7060c005058fee07163286f47c9beaaebcaa950fe289aa46e8a5e09";

/* STATIC FUNCTIONS **********************************************************/

/**
 * \brief Retrieves the password for the secure key handler.
 *
 * \param buffer The buffer where to write the password.
 * \param buffer_len The size of the buffer.
 *
 * \return 0 if the password was successfully retrieved, -1 otherwise.
 */
static int32_t
get_passphrase(byte_t* buffer, const size_t buffer_len)
{
  if (buffer_len < strlen(PASSWORD))
  {
    return -1;
  }

  (void)memcpy(buffer, PASSWORD, strlen(PASSWORD));

  return (int32_t)strlen(PASSWORD);
}

/**
 * \brief Retrieves an invalid password for the secure key handler.
 * \return -1.
 */
static int32_t
get_invalid_passphrase(byte_t*, const size_t)
{
  return -1;
}

/**
 * \brief Converts hex string to byte array.
 *
 * \param hex The hex string.
 * \param buffer The buffer where to write the byte array.
 * \param buffer_length The size of the buffer.
 */
static void
from_hex_to_buffer(const char* hex, byte_t* buffer, const size_t buffer_length)
{
  for (size_t i = 0; i < buffer_length; ++i)
  {
#ifdef _MSC_VER
    sscanf_s(&hex[2 * i], "%2hhx", &buffer[i]);
#else
    sscanf(&hex[2 * i], "%2hhx", &buffer[i]);
#endif
  }
}

/**
 * \brief Retrieves a password that does not match the one the key material was encrypted with.
 *
 * \param buffer The buffer where to write the password.
 * \param buffer_len The size of the buffer.
 *
 * \return The length of the password, -1 otherwise.
 */
static int32_t
get_wrong_passphrase(byte_t* buffer, const size_t buffer_len)
{
  if (buffer_len < strlen(WRONG_PASSWORD))
  {
    return -1;
  }

  (void)memcpy(buffer, WRONG_PASSWORD, strlen(WRONG_PASSWORD));

  return (int32_t)strlen(WRONG_PASSWORD);
}

/**
 * \brief Creates a sub transaction from its CBOR hex string.
 *
 * \param cbor The CBOR hex string of the sub transaction.
 *
 * \return The sub transaction. The caller is responsible for releasing it.
 */
static cardano_sub_transaction_t*
new_default_sub_transaction(const char* cbor)
{
  cardano_sub_transaction_t* sub_transaction = nullptr;
  cardano_cbor_reader_t*     reader          = cardano_cbor_reader_from_hex(cbor, strlen(cbor));

  EXPECT_EQ(cardano_sub_transaction_from_cbor(reader, &sub_transaction), CARDANO_SUCCESS);

  cardano_cbor_reader_unref(&reader);

  return sub_transaction;
}

/**
 * \brief Creates a BIP32 software secure key handler from the test entropy.
 *
 * \param get_passphrase_func The callback the handler uses to get the passphrase.
 *
 * \return The secure key handler. The caller is responsible for releasing it.
 */
static cardano_secure_key_handler_t*
new_bip32_key_handler(cardano_get_passphrase_func_t get_passphrase_func)
{
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  EXPECT_EQ(cardano_software_secure_key_handler_new(entropy_bytes, strlen(ENTROPY_BYTES) / 2, (const byte_t*)&PASSWORD[0], strlen(PASSWORD), get_passphrase_func, &key_handler), CARDANO_SUCCESS);

  return key_handler;
}

/**
 * \brief Creates an Ed25519 software secure key handler from a private key.
 *
 * \param private_key_hex The private key as a hex string, either a normal or an extended key.
 * \param get_passphrase_func The callback the handler uses to get the passphrase.
 *
 * \return The secure key handler. The caller is responsible for releasing it.
 */
static cardano_secure_key_handler_t*
new_ed25519_key_handler(const char* private_key_hex, cardano_get_passphrase_func_t get_passphrase_func)
{
  cardano_secure_key_handler_t*  key_handler = nullptr;
  cardano_ed25519_private_key_t* private_key = nullptr;

  if (strlen(private_key_hex) == 128U)
  {
    EXPECT_EQ(cardano_ed25519_private_key_from_extended_hex(private_key_hex, strlen(private_key_hex), &private_key), CARDANO_SUCCESS);
  }
  else
  {
    EXPECT_EQ(cardano_ed25519_private_key_from_normal_hex(private_key_hex, strlen(private_key_hex), &private_key), CARDANO_SUCCESS);
  }

  EXPECT_EQ(cardano_software_secure_key_handler_ed25519_new(private_key, (const byte_t*)&PASSWORD[0], strlen(PASSWORD), get_passphrase_func, &key_handler), CARDANO_SUCCESS);

  cardano_ed25519_private_key_unref(&private_key);

  return key_handler;
}

/**
 * \brief Gets the public key a BIP32 secure key handler reports for a derivation path.
 *
 * The key is derived from the extended account public key of the handler, so it does not depend on the signing path.
 *
 * \param key_handler The secure key handler.
 * \param path The derivation path of the key.
 *
 * \return The public key. The caller is responsible for releasing it.
 */
static cardano_ed25519_public_key_t*
get_bip32_public_key(cardano_secure_key_handler_t* key_handler, const cardano_derivation_path_t& path)
{
  cardano_bip32_public_key_t*   account_public_key = nullptr;
  cardano_bip32_public_key_t*   derived_public_key = nullptr;
  cardano_ed25519_public_key_t* public_key         = nullptr;
  const uint32_t                indices[2]         = { (uint32_t)path.role, (uint32_t)path.index };

  EXPECT_EQ(cardano_secure_key_handler_bip32_get_extended_account_public_key(key_handler, { path.purpose, path.coin_type, path.account }, &account_public_key), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_bip32_public_key_derive(account_public_key, indices, 2, &derived_public_key), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_bip32_public_key_to_ed25519_key(derived_public_key, &public_key), CARDANO_SUCCESS);

  cardano_bip32_public_key_unref(&account_public_key);
  cardano_bip32_public_key_unref(&derived_public_key);

  return public_key;
}

/**
 * \brief Expects a vkey witness to carry the given public key and a signature of the given id that verifies with it.
 *
 * \param vkey_witness_set The vkey witness set that holds the witness.
 * \param index The index of the witness in the set.
 * \param public_key The public key the witness is expected to carry.
 * \param public_key_hex The same public key, pinned as a hex string.
 * \param id The id that was signed.
 */
static void
expect_witness_signs(
  const cardano_vkey_witness_set_t*   vkey_witness_set,
  const size_t                        index,
  const cardano_ed25519_public_key_t* public_key,
  const char*                         public_key_hex,
  const cardano_blake2b_hash_t*       id)
{
  cardano_vkey_witness_t* witness = nullptr;

  ASSERT_EQ(cardano_vkey_witness_set_get(vkey_witness_set, index, &witness), CARDANO_SUCCESS);

  cardano_ed25519_signature_t*  signature = cardano_vkey_witness_get_signature(witness);
  cardano_ed25519_public_key_t* vkey      = cardano_vkey_witness_get_vkey(witness);

  char vkey_hex[128]     = { 0 };
  char expected_hex[128] = { 0 };

  EXPECT_EQ(cardano_ed25519_public_key_to_hex(vkey, vkey_hex, cardano_ed25519_public_key_get_hex_size(vkey)), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_ed25519_public_key_to_hex(public_key, expected_hex, cardano_ed25519_public_key_get_hex_size(public_key)), CARDANO_SUCCESS);

  EXPECT_STREQ(vkey_hex, expected_hex);
  EXPECT_STREQ(vkey_hex, public_key_hex);
  EXPECT_TRUE(cardano_ed25519_public_verify(public_key, signature, cardano_blake2b_hash_get_data(id), cardano_blake2b_hash_get_bytes_size(id)));

  cardano_ed25519_signature_unref(&signature);
  cardano_ed25519_public_key_unref(&vkey);
  cardano_vkey_witness_unref(&witness);
}

/**
 * \brief Expects a sub transaction to have the given id and the given body bytes.
 *
 * \param sub_transaction The sub transaction to check.
 * \param id_hex The expected id as a hex string.
 * \param body_cbor The expected CBOR hex string of the body.
 */
static void
expect_id_and_body(cardano_sub_transaction_t* sub_transaction, const char* id_hex, const char* body_cbor)
{
  cardano_blake2b_hash_t*         id     = cardano_sub_transaction_get_id(sub_transaction);
  cardano_sub_transaction_body_t* body   = cardano_sub_transaction_get_body(sub_transaction);
  cardano_cbor_writer_t*          writer = cardano_cbor_writer_new();

  char actual_id_hex[128] = { 0 };

  EXPECT_EQ(cardano_blake2b_hash_to_hex(id, actual_id_hex, cardano_blake2b_hash_get_hex_size(id)), CARDANO_SUCCESS);
  EXPECT_STREQ(actual_id_hex, id_hex);

  EXPECT_EQ(cardano_sub_transaction_body_to_cbor(body, writer), CARDANO_SUCCESS);

  const size_t hex_size = cardano_cbor_writer_get_hex_size(writer);
  char*        hex      = (char*)malloc(hex_size);

  ASSERT_EQ(cardano_cbor_writer_encode_hex(writer, hex, hex_size), CARDANO_SUCCESS);
  EXPECT_STREQ(hex, body_cbor);

  free(hex);
  cardano_cbor_writer_unref(&writer);
  cardano_sub_transaction_body_unref(&body);
  cardano_blake2b_hash_unref(&id);
}

/* UNIT TESTS ****************************************************************/

TEST(cardano_software_secure_key_handler_new, canCreateABip32SecureKeyHandler)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_bip32_public_key_t* extended_account_0_pub_key = nullptr;

  error = cardano_secure_key_handler_bip32_get_extended_account_public_key(key_handler, { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U }, &extended_account_0_pub_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  const size_t hex_size = cardano_bip32_public_key_get_hex_size(extended_account_0_pub_key);
  char         hex[1024];

  error = cardano_bip32_public_key_to_hex(extended_account_0_pub_key, hex, hex_size);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  EXPECT_STREQ(hex, EXTENDED_ACCOUNT_0_PUB_KEY);

  // Cleanup
  cardano_secure_key_handler_unref(&key_handler);
  cardano_bip32_public_key_unref(&extended_account_0_pub_key);
  free(key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_transaction, canSignTransactionWithBip32SecureKeyHandler)
{
  // Arrange
  cardano_transaction_t* transaction = nullptr;
  cardano_cbor_reader_t* reader      = cardano_cbor_reader_from_hex(TX_CBOR, strlen(TX_CBOR));

  cardano_error_t error = cardano_transaction_from_cbor(reader, &transaction);

  cardano_cbor_reader_unref(&reader);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_vkey_witness_set_t* vkey_witness_set = nullptr;
  cardano_derivation_path_t   path[]           = {
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U },
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 2U, 0U },
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 3U, 0U },
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 4U, 0U }
  };

  error = cardano_secure_key_handler_bip32_sign_transaction(key_handler, transaction, &path[0], 4, &vkey_witness_set);

  EXPECT_EQ(error, CARDANO_SUCCESS);
  EXPECT_EQ(cardano_vkey_witness_set_get_length(vkey_witness_set), 4);

  for (size_t i = 0; i < 4; ++i)
  {
    cardano_vkey_witness_t* witness = NULL;

    error = cardano_vkey_witness_set_get(vkey_witness_set, i, &witness);

    EXPECT_EQ(error, CARDANO_SUCCESS);

    cardano_ed25519_signature_t*  signature = cardano_vkey_witness_get_signature(witness);
    cardano_ed25519_public_key_t* key       = cardano_vkey_witness_get_vkey(witness);

    EXPECT_NE(signature, nullptr);
    EXPECT_NE(key, nullptr);

    const size_t sig_hex_size = cardano_ed25519_signature_get_hex_size(signature);
    char         sig_hex[1024];

    error = cardano_ed25519_signature_to_hex(signature, sig_hex, sig_hex_size);

    EXPECT_EQ(error, CARDANO_SUCCESS);

    const size_t key_hex_size = cardano_ed25519_public_key_get_hex_size(key);
    char         key_hex[1024];

    error = cardano_ed25519_public_key_to_hex(key, key_hex, key_hex_size);

    EXPECT_EQ(error, CARDANO_SUCCESS);

    EXPECT_STREQ(sig_hex, VK_WITNESS_SIGNATURES[i]);
    EXPECT_STREQ(key_hex, VK_WITNESS_KEYS[i]);

    cardano_vkey_witness_unref(&witness);

    cardano_ed25519_signature_unref(&signature);
    cardano_ed25519_public_key_unref(&key);
  }

  // Cleanup
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_transaction_unref(&transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_transaction, failsWithInvalidPassword)
{
  // Arrange
  cardano_transaction_t* transaction = nullptr;
  cardano_cbor_reader_t* reader      = cardano_cbor_reader_from_hex(TX_CBOR, strlen(TX_CBOR));

  cardano_error_t error = cardano_transaction_from_cbor(reader, &transaction);

  cardano_cbor_reader_unref(&reader);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_invalid_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_vkey_witness_set_t* vkey_witness_set = nullptr;
  cardano_derivation_path_t   path[]           = {
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U },
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 2U, 0U },
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 3U, 0U },
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 4U, 0U }
  };

  error = cardano_secure_key_handler_bip32_sign_transaction(key_handler, transaction, &path[0], 4, &vkey_witness_set);

  EXPECT_EQ(error, CARDANO_ERROR_INVALID_PASSPHRASE);

  // Cleanup
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_transaction_unref(&transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_serialize, canSerializeBip32SecureKeyHandler)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_buffer_t* buffer = NULL;

  error = cardano_secure_key_handler_serialize(key_handler, &buffer);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  ASSERT_GE(cardano_buffer_get_size(buffer), 6U);
  EXPECT_EQ(cardano_buffer_get_data(buffer)[5], (uint8_t)CARDANO_SECURE_KEY_HANDLER_TYPE_BIP32);

  // deserialize it and compare key
  cardano_secure_key_handler_t* deserialized_key_handler = nullptr;

  error = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), &get_passphrase, &deserialized_key_handler);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_bip32_public_key_t* extended_account_0_pub_key = nullptr;

  error = cardano_secure_key_handler_bip32_get_extended_account_public_key(deserialized_key_handler, { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U }, &extended_account_0_pub_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  const size_t hex_size = cardano_bip32_public_key_get_hex_size(extended_account_0_pub_key);
  char         hex[1024];

  error = cardano_bip32_public_key_to_hex(extended_account_0_pub_key, hex, hex_size);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  EXPECT_STREQ(hex, EXTENDED_ACCOUNT_0_PUB_KEY);

  // Cleanup
  cardano_buffer_unref(&buffer);
  cardano_secure_key_handler_unref(&key_handler);
  cardano_secure_key_handler_unref(&deserialized_key_handler);
  cardano_bip32_public_key_unref(&extended_account_0_pub_key);
}

TEST(cardano_software_secure_key_handler_deserialize, copiesHandlerNameWithoutOverReadingTheLiteral)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_buffer_t* buffer = NULL;
  error                    = cardano_secure_key_handler_serialize(key_handler, &buffer);
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_secure_key_handler_t* deserialized_key_handler = nullptr;
  error                                                  = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), &get_passphrase, &deserialized_key_handler);
  EXPECT_EQ(error, CARDANO_SUCCESS);

  // Assert
  const char* name = cardano_secure_key_handler_get_name(deserialized_key_handler);
  EXPECT_STREQ(name, "BIP32 Software Secure Key Handler");

  const size_t name_len = strlen(name);

  for (size_t i = name_len + 1U; i < 256U; ++i)
  {
    EXPECT_EQ(name[i], '\0') << "leaked non-zero byte at name[" << i << "]";
  }

  // Cleanup
  cardano_buffer_unref(&buffer);
  cardano_secure_key_handler_unref(&key_handler);
  cardano_secure_key_handler_unref(&deserialized_key_handler);
}

TEST(cardano_secure_key_handler_bip32_get_extended_account_public_key, returnsErrorIfInvalidPassword)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_invalid_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_bip32_public_key_t* extended_account_0_pub_key = nullptr;

  error = cardano_secure_key_handler_bip32_get_extended_account_public_key(key_handler, { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U }, &extended_account_0_pub_key);

  EXPECT_EQ(error, CARDANO_ERROR_INVALID_PASSPHRASE);

  // Cleanup
  cardano_secure_key_handler_unref(&key_handler);
  cardano_bip32_public_key_unref(&extended_account_0_pub_key);
}

TEST(cardano_software_secure_key_handler_new, canCreateAEd25519ExtendedSecureKeyHandler)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  cardano_error_t error = cardano_ed25519_private_key_from_extended_bytes(key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_ed25519_public_key_t* public_key = nullptr;

  error = cardano_secure_key_handler_ed25519_get_public_key(key_handler, &public_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  const size_t hex_size = cardano_ed25519_public_key_get_hex_size(public_key);
  char         hex[1024];

  error = cardano_ed25519_public_key_to_hex(public_key, hex, hex_size);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  EXPECT_STREQ(hex, ED25519_PUBLIC_KEY_HEX);

  // Cleanup
  cardano_secure_key_handler_unref(&key_handler);
  cardano_ed25519_public_key_unref(&public_key);
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_transaction, canSignTransactionWithEd25519ExtendedSecureKeyHandler)
{
  // Arrange
  cardano_transaction_t* transaction = nullptr;
  cardano_cbor_reader_t* reader      = cardano_cbor_reader_from_hex(TX_CBOR, strlen(TX_CBOR));

  cardano_error_t error = cardano_transaction_from_cbor(reader, &transaction);

  cardano_cbor_reader_unref(&reader);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  error = cardano_ed25519_private_key_from_extended_bytes(key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_vkey_witness_set_t* vkey_witness_set = nullptr;

  error = cardano_secure_key_handler_ed25519_sign_transaction(key_handler, transaction, &vkey_witness_set);

  EXPECT_EQ(error, CARDANO_SUCCESS);
  EXPECT_EQ(cardano_vkey_witness_set_get_length(vkey_witness_set), 1);

  cardano_vkey_witness_t* witness = NULL;

  error = cardano_vkey_witness_set_get(vkey_witness_set, 0, &witness);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_ed25519_signature_t*  signature = cardano_vkey_witness_get_signature(witness);
  cardano_ed25519_public_key_t* key       = cardano_vkey_witness_get_vkey(witness);

  EXPECT_NE(signature, nullptr);
  EXPECT_NE(key, nullptr);

  const size_t sig_hex_size = cardano_ed25519_signature_get_hex_size(signature);
  char         sig_hex[1024];

  error = cardano_ed25519_signature_to_hex(signature, sig_hex, sig_hex_size);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  const size_t key_hex_size = cardano_ed25519_public_key_get_hex_size(key);
  char         key_hex[1024];

  error = cardano_ed25519_public_key_to_hex(key, key_hex, key_hex_size);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  EXPECT_STREQ(sig_hex, VK_WITNESS_SIGNATURE_0);

  EXPECT_STREQ(key_hex, VK_WITNESS_KEY_0);

  // Cleanup
  cardano_vkey_witness_unref(&witness);
  cardano_ed25519_signature_unref(&signature);
  cardano_ed25519_public_key_unref(&key);
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_transaction_unref(&transaction);
  cardano_secure_key_handler_unref(&key_handler);
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_transaction, failsWhenPasswordIsInvalid)
{
  // Arrange
  cardano_transaction_t* transaction = nullptr;
  cardano_cbor_reader_t* reader      = cardano_cbor_reader_from_hex(TX_CBOR, strlen(TX_CBOR));

  cardano_error_t error = cardano_transaction_from_cbor(reader, &transaction);

  cardano_cbor_reader_unref(&reader);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  error = cardano_ed25519_private_key_from_extended_bytes(key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_invalid_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_vkey_witness_set_t* vkey_witness_set = nullptr;

  error = cardano_secure_key_handler_ed25519_sign_transaction(key_handler, transaction, &vkey_witness_set);

  EXPECT_EQ(error, CARDANO_ERROR_INVALID_PASSPHRASE);

  // Cleanup
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_transaction_unref(&transaction);
  cardano_secure_key_handler_unref(&key_handler);
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_software_secure_key_handler_new, canCreateAEd25519NormalSecureKeyHandler)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_NOR_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_NOR_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  cardano_error_t error = cardano_ed25519_private_key_from_normal_bytes(key_bytes, strlen(ED25519_NOR_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_ed25519_public_key_t* public_key = nullptr;

  error = cardano_secure_key_handler_ed25519_get_public_key(key_handler, &public_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  const size_t hex_size = cardano_ed25519_public_key_get_hex_size(public_key);
  char         hex[1024];

  error = cardano_ed25519_public_key_to_hex(public_key, hex, hex_size);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  EXPECT_STREQ(hex, ED25519_NOR_PUBLIC_KEY_HEX);

  // Cleanup
  cardano_secure_key_handler_unref(&key_handler);
  cardano_ed25519_public_key_unref(&public_key);
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_secure_software_key_handler_ed25519_get_public_key, returnsErrorIfInvalidPassword)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_NOR_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_NOR_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  cardano_error_t error = cardano_ed25519_private_key_from_normal_bytes(key_bytes, strlen(ED25519_NOR_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_invalid_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_ed25519_public_key_t* public_key = nullptr;

  error = cardano_secure_key_handler_ed25519_get_public_key(key_handler, &public_key);

  EXPECT_EQ(error, CARDANO_ERROR_INVALID_PASSPHRASE);

  // Cleanup
  cardano_secure_key_handler_unref(&key_handler);
  cardano_ed25519_public_key_unref(&public_key);
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_transaction, canSignTransactionWithEd25519NormalSecureKeyHandler)
{
  // Arrange
  cardano_transaction_t* transaction = nullptr;
  cardano_cbor_reader_t* reader      = cardano_cbor_reader_from_hex(TX_CBOR, strlen(TX_CBOR));

  cardano_error_t error = cardano_transaction_from_cbor(reader, &transaction);

  cardano_cbor_reader_unref(&reader);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_NOR_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_NOR_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  error = cardano_ed25519_private_key_from_normal_bytes(key_bytes, strlen(ED25519_NOR_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_vkey_witness_set_t* vkey_witness_set = nullptr;

  error = cardano_secure_key_handler_ed25519_sign_transaction(key_handler, transaction, &vkey_witness_set);

  EXPECT_EQ(error, CARDANO_SUCCESS);
  EXPECT_EQ(cardano_vkey_witness_set_get_length(vkey_witness_set), 1);

  cardano_vkey_witness_t* witness = NULL;

  error = cardano_vkey_witness_set_get(vkey_witness_set, 0, &witness);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_ed25519_signature_t*  signature = cardano_vkey_witness_get_signature(witness);
  cardano_ed25519_public_key_t* key       = cardano_vkey_witness_get_vkey(witness);

  EXPECT_NE(signature, nullptr);
  EXPECT_NE(key, nullptr);

  const size_t sig_hex_size = cardano_ed25519_signature_get_hex_size(signature);
  char         sig_hex[1024];

  error = cardano_ed25519_signature_to_hex(signature, sig_hex, sig_hex_size);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  const size_t key_hex_size = cardano_ed25519_public_key_get_hex_size(key);
  char         key_hex[1024];

  error = cardano_ed25519_public_key_to_hex(key, key_hex, key_hex_size);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  EXPECT_STREQ(sig_hex, "86576c12e53d8721801580fbfe6c72b814c43069f3aa200fc0c28acd78b80ed0b4b3a8cac7060c005058fee07163286f47c9beaaebcaa950fe289aa46e8a5e09");

  EXPECT_STREQ(key_hex, ED25519_NOR_PUBLIC_KEY_HEX);

  // Cleanup
  cardano_vkey_witness_unref(&witness);
  cardano_ed25519_signature_unref(&signature);
  cardano_ed25519_public_key_unref(&key);
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_transaction_unref(&transaction);
  cardano_secure_key_handler_unref(&key_handler);
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_transaction, signingTwiceWithTheSameKeyLeavesOneWitness)
{
  // Arrange
  cardano_transaction_t* transaction = nullptr;
  cardano_cbor_reader_t* reader      = cardano_cbor_reader_from_hex(TX_CBOR, strlen(TX_CBOR));

  EXPECT_EQ(cardano_transaction_from_cbor(reader, &transaction), CARDANO_SUCCESS);

  cardano_cbor_reader_unref(&reader);

  cardano_secure_key_handler_t*  key_handler = nullptr;
  cardano_ed25519_private_key_t* private_key = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_NOR_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_NOR_PRIVATE_KEY_HEX) / 2);

  EXPECT_EQ(cardano_ed25519_private_key_from_normal_bytes(key_bytes, strlen(ED25519_NOR_PRIVATE_KEY_HEX) / 2, &private_key), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_software_secure_key_handler_ed25519_new(private_key, (const byte_t*)&PASSWORD[0], strlen(PASSWORD), &get_passphrase, &key_handler), CARDANO_SUCCESS);

  // Act
  for (size_t i = 0U; i < 2U; ++i)
  {
    cardano_vkey_witness_set_t* vkey_witness_set = nullptr;

    EXPECT_EQ(cardano_secure_key_handler_ed25519_sign_transaction(key_handler, transaction, &vkey_witness_set), CARDANO_SUCCESS);
    EXPECT_EQ(cardano_transaction_apply_vkey_witnesses(transaction, vkey_witness_set), CARDANO_SUCCESS);

    cardano_vkey_witness_set_unref(&vkey_witness_set);
  }

  // Assert
  cardano_witness_set_t*      witness_set = cardano_transaction_get_witness_set(transaction);
  cardano_vkey_witness_set_t* vkeys       = cardano_witness_set_get_vkeys(witness_set);
  cardano_cbor_writer_t*      writer      = cardano_cbor_writer_new();

  EXPECT_EQ(cardano_vkey_witness_set_get_length(vkeys), 1U);
  EXPECT_EQ(cardano_vkey_witness_set_to_cbor(vkeys, writer), CARDANO_SUCCESS);

  const size_t hex_size = cardano_cbor_writer_get_hex_size(writer);
  char*        hex      = (char*)malloc(hex_size);

  EXPECT_EQ(cardano_cbor_writer_encode_hex(writer, hex, hex_size), CARDANO_SUCCESS);
  EXPECT_STREQ(hex, ED25519_NOR_VKEY_WITNESS_SET_CBOR);

  // Cleanup
  cardano_cbor_writer_unref(&writer);
  cardano_vkey_witness_set_unref(&vkeys);
  cardano_witness_set_unref(&witness_set);
  cardano_transaction_unref(&transaction);
  cardano_secure_key_handler_unref(&key_handler);
  cardano_ed25519_private_key_unref(&private_key);
  free(hex);
}

TEST(cardano_software_secure_key_handler_serialize, canSerializeEd25519SecureKeyHandler)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  cardano_error_t error = cardano_ed25519_private_key_from_extended_bytes(key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_buffer_t* buffer = NULL;

  error = cardano_secure_key_handler_serialize(key_handler, &buffer);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  ASSERT_GE(cardano_buffer_get_size(buffer), 6U);
  EXPECT_EQ(cardano_buffer_get_data(buffer)[5], (uint8_t)CARDANO_SECURE_KEY_HANDLER_TYPE_ED25519);

  // deserialize it and compare key
  cardano_secure_key_handler_t* deserialized_key_handler = nullptr;

  error = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), &get_passphrase, &deserialized_key_handler);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_ed25519_public_key_t* public_key = nullptr;

  error = cardano_secure_key_handler_ed25519_get_public_key(deserialized_key_handler, &public_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  const size_t hex_size = cardano_ed25519_public_key_get_hex_size(public_key);
  char         hex[1024];

  error = cardano_ed25519_public_key_to_hex(public_key, hex, hex_size);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  EXPECT_STREQ(hex, ED25519_PUBLIC_KEY_HEX);

  // Cleanup
  cardano_buffer_unref(&buffer);
  cardano_secure_key_handler_unref(&key_handler);
  cardano_secure_key_handler_unref(&deserialized_key_handler);
  cardano_ed25519_public_key_unref(&public_key);
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_software_secure_key_handler_new, returnsErrorIfEntropyBytesIsNull)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  cardano_error_t error = cardano_software_secure_key_handler_new(
    nullptr,
    0,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);
}

TEST(cardano_software_secure_key_handler_new, returnsErrorIfEntropyBytesIsNotNullButSizeIsZero)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1] = { 0 };

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    0,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_INVALID_ARGUMENT);
}

TEST(cardano_software_secure_key_handler_new, returnsErrorIfPasswordIsNull)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    nullptr,
    0,
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);
}

TEST(cardano_software_secure_key_handler_new, returnsErrorIfPasswordIsNoNtullButSizeIsZero)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    0,
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_INVALID_ARGUMENT);
}

TEST(cardano_software_secure_key_handler_new, returnsErrorIfGetPassphraseIsNull)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    nullptr,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);
}

TEST(cardano_software_secure_key_handler_new, returnsErrorIfKeyHandlerIsNull)
{
  // Arrange
  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    nullptr);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);
}

TEST(cardano_software_secure_key_handler_new, returnsErrorIfMemoryAllocationFails)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  // Act
  reset_allocators_run_count();
  cardano_set_allocators(fail_right_away_malloc, realloc, free);

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);

  reset_allocators_run_count();
  cardano_set_allocators(fail_after_one_malloc, realloc, free);

  error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);

  // Cleanup
  cardano_secure_key_handler_unref(&key_handler);
  cardano_set_allocators(malloc, realloc, free);
}

TEST(cardano_software_secure_key_handler_new, doesNotLeakWhenAnyAllocationFails)
{
  // Arrange
  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  for (int limit = 0; limit < 24; ++limit)
  {
    cardano_secure_key_handler_t* key_handler = nullptr;

    reset_allocators_run_count();
    set_malloc_limit(limit);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);

    cardano_error_t error = cardano_software_secure_key_handler_new(
      entropy_bytes,
      strlen(ENTROPY_BYTES) / 2,
      (const byte_t*)&PASSWORD[0],
      strlen(PASSWORD),
      &get_passphrase,
      &key_handler);

    reset_limited_malloc();
    cardano_set_allocators(malloc, realloc, free);

    if (error == CARDANO_SUCCESS)
    {
      EXPECT_THAT(key_handler, testing::Not((cardano_secure_key_handler_t*)nullptr));
      cardano_secure_key_handler_unref(&key_handler);
    }
    else
    {
      EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);
      EXPECT_EQ(key_handler, (cardano_secure_key_handler_t*)nullptr);
    }
  }
}

TEST(cardano_software_secure_key_handler_ed25519_new, returnsErrorIfPrivateKeyIsNull)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  cardano_error_t error = cardano_software_secure_key_handler_ed25519_new(
    nullptr,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);
}

TEST(cardano_software_secure_key_handler_ed25519_new, returnsErrorIfPasswordIsNull)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  cardano_error_t error = cardano_ed25519_private_key_from_extended_bytes(key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    nullptr,
    0,
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);

  // Cleanup
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_software_secure_key_handler_ed25519_new, returnsErrorIfPasswordIsNotNullButSizeIsZero)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  cardano_error_t error = cardano_ed25519_private_key_from_extended_bytes(key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    0,
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_INVALID_ARGUMENT);

  // Cleanup
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_software_secure_key_handler_ed25519_new, returnsErrorIfGetPassphraseIsNull)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  cardano_error_t error = cardano_ed25519_private_key_from_extended_bytes(key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    nullptr,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);

  // Cleanup
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_software_secure_key_handler_ed25519_new, returnsErrorIfKeyHandlerIsNull)
{
  // Arrange
  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  cardano_error_t error = cardano_ed25519_private_key_from_extended_bytes(key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    nullptr);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);

  // Cleanup
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_software_secure_key_handler_ed25519_new, returnsErrorIfMemoryAllocationFails)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  cardano_error_t error = cardano_ed25519_private_key_from_extended_bytes(key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  // Act
  reset_allocators_run_count();
  cardano_set_allocators(fail_right_away_malloc, realloc, free);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);

  reset_allocators_run_count();
  cardano_set_allocators(fail_after_one_malloc, realloc, free);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);

  // Cleanup
  cardano_secure_key_handler_unref(&key_handler);
  cardano_ed25519_private_key_unref(&private_key);
  cardano_set_allocators(malloc, realloc, free);
}

TEST(cardano_software_secure_key_handler_serialize, returnsErrorIfKeyHandlerIsNull)
{
  // Arrange
  cardano_buffer_t* buffer = NULL;

  cardano_error_t error = cardano_secure_key_handler_serialize(nullptr, &buffer);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);
}

TEST(cardano_software_secure_key_handler_serialize, returnsErrorIfBufferIsNull)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_secure_key_handler_serialize(key_handler, nullptr);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);

  // Cleanup
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_serialize, returnsErrorIfMemoryAllocationFails)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  cardano_error_t error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  // Act
  reset_allocators_run_count();
  cardano_set_allocators(fail_right_away_malloc, realloc, free);

  cardano_buffer_t* buffer = NULL;

  error = cardano_secure_key_handler_serialize(key_handler, &buffer);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);

  reset_allocators_run_count();
  cardano_set_allocators(fail_after_one_malloc, realloc, free);

  error = cardano_secure_key_handler_serialize(key_handler, &buffer);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);

  // Cleanup
  cardano_secure_key_handler_unref(&key_handler);
  cardano_set_allocators(malloc, realloc, free);
}

TEST(cardano_software_secure_key_handler_deserialize, returnsErrorIfBufferIsNull)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  cardano_error_t error = cardano_software_secure_key_handler_deserialize(nullptr, 0, &get_passphrase, &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);
}

TEST(cardano_software_secure_key_handler_deserialize, returnsErrorIfGetPassphraseIsNull)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  cardano_buffer_t* buffer = cardano_buffer_from_hex(SERIALIZED_BIP32_KEY_HANDLER, strlen(SERIALIZED_BIP32_KEY_HANDLER));

  cardano_error_t error = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), nullptr, &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);

  // Cleanup
  cardano_buffer_unref(&buffer);
}

TEST(cardano_software_secure_key_handler_deserialize, returnsErrorIfKeyHandlerIsNull)
{
  // Arrange
  cardano_buffer_t* buffer = cardano_buffer_from_hex(SERIALIZED_BIP32_KEY_HANDLER, strlen(SERIALIZED_BIP32_KEY_HANDLER));

  cardano_error_t error = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), &get_passphrase, nullptr);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_POINTER_IS_NULL);

  // Cleanup
  cardano_buffer_unref(&buffer);
}

TEST(cardano_software_secure_key_handler_deserialize, doesntCrashIfInvalidSerializedData)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  cardano_buffer_t* buffer = cardano_buffer_from_hex(SERIALIZED_BIP32_KEY_HANDLER, strlen(SERIALIZED_BIP32_KEY_HANDLER));

  for (size_t i = 0; i < cardano_buffer_get_size(buffer) - 1; ++i)
  {
    cardano_error_t error = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), i, &get_passphrase, &key_handler);

    EXPECT_NE(error, CARDANO_SUCCESS);
  }

  // Cleanup
  cardano_buffer_unref(&buffer);
}

TEST(cardano_software_secure_key_handler_deserialize, returnErrorIfInvalidMagic)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  const char* INVALID_SER_DATA = "1a0a0a0a01010000005c97db5e09b3a4919ec75ed1126056241a1e5278731c2e0b01bea0a5f42c22db4131e0a4bbe75633677eb0e60e2ecd3520178f85c7e0d4be77a449087fe9674ee52f946b07c1b56d228c496ec0d36dd44212ba8af0f6eed1a82194dd69f479c603";

  cardano_buffer_t* buffer = cardano_buffer_from_hex(INVALID_SER_DATA, strlen(INVALID_SER_DATA));

  // Act
  cardano_error_t error = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), &get_passphrase, &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_INVALID_MAGIC);

  // Cleanup
  cardano_buffer_unref(&buffer);
}

TEST(cardano_software_secure_key_handler_deserialize, returnErrorIfInvalidVersion)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  const char* INVALID_SER_DATA = "0a0a0a0a03010000005c97db5e09b3a4919ec75ed1126056241a1e5278731c2e0b01bea0a5f42c22db4131e0a4bbe75633677eb0e60e2ecd3520178f85c7e0d4be77a449087fe9674ee52f946b07c1b56d228c496ec0d36dd44212ba8af0f6eed1a82194dd69f479c603";

  cardano_buffer_t* buffer = cardano_buffer_from_hex(INVALID_SER_DATA, strlen(INVALID_SER_DATA));

  // Act
  cardano_error_t error = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), &get_passphrase, &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_DECODING);

  // Cleanup
  cardano_buffer_unref(&buffer);
}

TEST(cardano_software_secure_key_handler_deserialize, returnErrorIfInvalidEncryptedDataSize)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  const char* INVALID_SER_DATA = "0a0a0a0a01010000000097db5e09b3a4919ec75ed1126056241a1e5278731c2e0b01bea0a5f42c22db4131e0a4bbe75633677eb0e60e2ecd3520178f85c7e0d4be77a449087fe9674ee52f946b07c1b56d228c496ec0d36dd44212ba8af0f6eed1a82194dd69f479c603";

  cardano_buffer_t* buffer = cardano_buffer_from_hex(INVALID_SER_DATA, strlen(INVALID_SER_DATA));

  // Act
  cardano_error_t error = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), &get_passphrase, &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_DECODING);

  // Cleanup
  cardano_buffer_unref(&buffer);
}

TEST(cardano_software_secure_key_handler_deserialize, rejectsTruncatedPayloadBeforeAllocatingIt)
{
  // Arrange
  // Only the input buffer's two allocations may succeed. An attempted payload
  // allocation would return MEMORY_ALLOCATION_FAILED instead of the bounds error.
  const uint32_t declared_sizes[] = { 1U, 4U, UINT32_MAX };

  for (const uint32_t declared_size: declared_sizes)
  {
    cardano_secure_key_handler_t* key_handler  = nullptr;
    byte_t                        serialized[] = { 0x0a, 0x0a, 0x0a, 0x0a, 1U, 1U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0U };
    serialized[6]                              = (byte_t)(declared_size >> 24U);
    serialized[7]                              = (byte_t)(declared_size >> 16U);
    serialized[8]                              = (byte_t)(declared_size >> 8U);
    serialized[9]                              = (byte_t)declared_size;

    reset_allocators_run_count();
    set_malloc_limit(2);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);

    // Act
    const cardano_error_t error = cardano_software_secure_key_handler_deserialize(serialized, sizeof(serialized), &get_passphrase, &key_handler);

    cardano_set_allocators(malloc, realloc, free);
    reset_allocators_run_count();
    reset_limited_malloc();

    // Assert
    EXPECT_EQ(error, CARDANO_ERROR_OUT_OF_BOUNDS_MEMORY_READ);
    EXPECT_EQ(key_handler, nullptr);
  }
}

TEST(cardano_software_secure_key_handler_deserialize, returnErrorIfInvalidChecksum)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  const char* INVALID_SER_DATA = "0a0a0a0a01010000005c97db5e09b3a4919ec75ed1126056241a1e5278731c2e0b01bea0a5f42c22db4131e0a4bbe75633677eb0e60e2ecd3520178f85c7e0d4be77a449087fe9674ee52f946b07c1b56d228c496ec0d36dd44212ba8af0f6eed1a82194dd69f479c600";

  cardano_buffer_t* buffer = cardano_buffer_from_hex(INVALID_SER_DATA, strlen(INVALID_SER_DATA));

  // Act
  cardano_error_t error = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), &get_passphrase, &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_CHECKSUM_MISMATCH);

  // Cleanup
  cardano_buffer_unref(&buffer);
}

TEST(cardano_software_secure_key_handler_deserialize, returnErrorIfInvalidKeyHandlerType)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  const char* INVALID_SER_DATA = "0a0a0a0a01030000005c97db5e09b3a4919ec75ed1126056241a1e5278731c2e0b01bea0a5f42c22db4131e0a4bbe75633677eb0e60e2ecd3520178f85c7e0d4be77a449087fe9674ee52f946b07c1b56d228c496ec0d36dd44212ba8af0f6eed1a82194dd691f128c21";

  cardano_buffer_t* buffer = cardano_buffer_from_hex(INVALID_SER_DATA, strlen(INVALID_SER_DATA));

  // Act
  cardano_error_t error = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), &get_passphrase, &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_DECODING);

  // Cleanup
  cardano_buffer_unref(&buffer);
}

TEST(cardano_software_secure_key_handler_deserialize, returnsErrorIfMemoryAllocationFails)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler = nullptr;

  cardano_buffer_t* buffer = cardano_buffer_from_hex(SERIALIZED_BIP32_KEY_HANDLER, strlen(SERIALIZED_BIP32_KEY_HANDLER));

  // Act
  for (int i = 0; i < 6; ++i)
  {
    reset_allocators_run_count();
    set_malloc_limit(i);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);

    const cardano_error_t error = cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), &get_passphrase, &key_handler);

    // Assert
    EXPECT_TRUE((error == CARDANO_ERROR_OUT_OF_BOUNDS_MEMORY_READ) || (error == CARDANO_ERROR_MEMORY_ALLOCATION_FAILED));
  }

  // Cleanup
  reset_allocators_run_count();
  reset_limited_malloc();
  cardano_buffer_unref(&buffer);
  cardano_set_allocators(malloc, realloc, free);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_transaction, returnsErrorOnMemoryAllocationFail)
{
  // Arrange
  cardano_transaction_t* transaction = nullptr;
  cardano_cbor_reader_t* reader      = cardano_cbor_reader_from_hex(TX_CBOR, strlen(TX_CBOR));

  cardano_error_t error = cardano_transaction_from_cbor(reader, &transaction);

  cardano_cbor_reader_unref(&reader);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t key_bytes[1024];
  from_hex_to_buffer(ED25519_PRIVATE_KEY_HEX, key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2);

  cardano_ed25519_private_key_t* private_key = nullptr;

  error = cardano_ed25519_private_key_from_extended_bytes(key_bytes, strlen(ED25519_PRIVATE_KEY_HEX) / 2, &private_key);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  error = cardano_software_secure_key_handler_ed25519_new(
    private_key,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_vkey_witness_set_t* vkey_witness_set = nullptr;

  for (int i = 0; i < 24; ++i)
  {
    reset_allocators_run_count();
    set_malloc_limit(i);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);

    error = cardano_secure_key_handler_ed25519_sign_transaction(key_handler, transaction, &vkey_witness_set);

    cardano_set_allocators(malloc, realloc, free);
    EXPECT_NE(error, CARDANO_SUCCESS);
  }

  // Cleanup
  reset_allocators_run_count();
  reset_limited_malloc();

  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_transaction_unref(&transaction);
  cardano_secure_key_handler_unref(&key_handler);
  cardano_ed25519_private_key_unref(&private_key);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_transaction, returnsMemoryAllocationErrorIfTransactionIdCannotBeComputed)
{
  // Arrange
  cardano_transaction_t* transaction = nullptr;
  cardano_cbor_reader_t* reader      = cardano_cbor_reader_from_hex(TX_CBOR, strlen(TX_CBOR));

  EXPECT_EQ(cardano_transaction_from_cbor(reader, &transaction), CARDANO_SUCCESS);

  cardano_cbor_reader_unref(&reader);

  cardano_secure_key_handler_t* key_handler      = new_ed25519_key_handler(ED25519_PRIVATE_KEY_HEX, &get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;

  reset_allocators_run_count();
  set_malloc_limit(0);
  cardano_set_allocators(fail_malloc_at_limit, realloc, free);

  // Act
  cardano_error_t error = cardano_secure_key_handler_ed25519_sign_transaction(key_handler, transaction, &vkey_witness_set);

  cardano_set_allocators(malloc, realloc, free);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  reset_allocators_run_count();
  reset_limited_malloc();

  cardano_transaction_unref(&transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_transaction, returnsErrorOnMemoryAllocationFail)
{
  // Arrange
  cardano_transaction_t* transaction = nullptr;
  cardano_cbor_reader_t* reader      = cardano_cbor_reader_from_hex(TX_CBOR, strlen(TX_CBOR));

  cardano_error_t error = cardano_transaction_from_cbor(reader, &transaction);

  cardano_cbor_reader_unref(&reader);

  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_secure_key_handler_t* key_handler = nullptr;

  byte_t entropy_bytes[1024];
  from_hex_to_buffer(ENTROPY_BYTES, entropy_bytes, strlen(ENTROPY_BYTES) / 2);

  error = cardano_software_secure_key_handler_new(
    entropy_bytes,
    strlen(ENTROPY_BYTES) / 2,
    (const byte_t*)&PASSWORD[0],
    strlen(PASSWORD),
    &get_passphrase,
    &key_handler);

  // Assert
  EXPECT_EQ(error, CARDANO_SUCCESS);

  cardano_vkey_witness_set_t* vkey_witness_set = nullptr;
  cardano_derivation_path_t   path             = { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U };

  bool succeeded = false;

  for (int i = 0; (i < 500) && !succeeded; ++i)
  {
    reset_allocators_run_count();
    set_malloc_limit(i);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);

    error = cardano_secure_key_handler_bip32_sign_transaction(key_handler, transaction, &path, 1, &vkey_witness_set);

    reset_allocators_run_count();
    reset_limited_malloc();
    cardano_set_allocators(malloc, realloc, free);

    if (error == CARDANO_SUCCESS)
    {
      succeeded = true;

      EXPECT_EQ(cardano_vkey_witness_set_get_length(vkey_witness_set), 1);

      cardano_vkey_witness_set_unref(&vkey_witness_set);
    }
    else
    {
      EXPECT_EQ(vkey_witness_set, nullptr);
    }
  }

  EXPECT_TRUE(succeeded);

  // Cleanup
  cardano_transaction_unref(&transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_transaction, returnsMemoryAllocationErrorIfTransactionIdCannotBeComputed)
{
  // Arrange
  cardano_transaction_t* transaction = nullptr;
  cardano_cbor_reader_t* reader      = cardano_cbor_reader_from_hex(TX_CBOR, strlen(TX_CBOR));

  EXPECT_EQ(cardano_transaction_from_cbor(reader, &transaction), CARDANO_SUCCESS);

  cardano_cbor_reader_unref(&reader);

  cardano_secure_key_handler_t* key_handler      = new_bip32_key_handler(&get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_derivation_path_t     path             = { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U };

  reset_allocators_run_count();
  set_malloc_limit(0);
  cardano_set_allocators(fail_malloc_at_limit, realloc, free);

  // Act
  cardano_error_t error = cardano_secure_key_handler_bip32_sign_transaction(key_handler, transaction, &path, 1, &vkey_witness_set);

  cardano_set_allocators(malloc, realloc, free);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  reset_allocators_run_count();
  reset_limited_malloc();

  cardano_transaction_unref(&transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_sub_transaction, canSignWithMoreDerivationPathsThanTheInitialCapacityOfTheWitnessSet)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction    = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler        = new_bip32_key_handler(&get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set   = nullptr;
  cardano_bip32_public_key_t*   account_public_key = nullptr;
  cardano_derivation_path_t     paths[128]         = {};

  for (size_t i = 0U; i < 128U; ++i)
  {
    paths[i] = { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, i };
  }

  // Act
  cardano_error_t error = cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, sub_transaction, &paths[0], 128, &vkey_witness_set);

  // Assert
  ASSERT_EQ(error, CARDANO_SUCCESS);
  ASSERT_EQ(cardano_vkey_witness_set_get_length(vkey_witness_set), 128);
  ASSERT_EQ(cardano_secure_key_handler_bip32_get_extended_account_public_key(key_handler, { paths[0].purpose, paths[0].coin_type, paths[0].account }, &account_public_key), CARDANO_SUCCESS);

  cardano_blake2b_hash_t* id = cardano_sub_transaction_get_id(sub_transaction);

  for (size_t i = 0U; i < 128U; ++i)
  {
    cardano_bip32_public_key_t*   derived_public_key = nullptr;
    cardano_ed25519_public_key_t* public_key         = nullptr;
    cardano_vkey_witness_t*       witness            = nullptr;
    const uint32_t                indices[2]         = { (uint32_t)paths[i].role, (uint32_t)paths[i].index };

    ASSERT_EQ(cardano_bip32_public_key_derive(account_public_key, indices, 2, &derived_public_key), CARDANO_SUCCESS);
    ASSERT_EQ(cardano_bip32_public_key_to_ed25519_key(derived_public_key, &public_key), CARDANO_SUCCESS);
    ASSERT_EQ(cardano_vkey_witness_set_get(vkey_witness_set, i, &witness), CARDANO_SUCCESS);

    cardano_ed25519_signature_t*  signature = cardano_vkey_witness_get_signature(witness);
    cardano_ed25519_public_key_t* vkey      = cardano_vkey_witness_get_vkey(witness);

    EXPECT_EQ(memcmp(cardano_ed25519_public_key_get_data(vkey), cardano_ed25519_public_key_get_data(public_key), cardano_ed25519_public_key_get_bytes_size(public_key)), 0);
    EXPECT_TRUE(cardano_ed25519_public_verify(public_key, signature, cardano_blake2b_hash_get_data(id), cardano_blake2b_hash_get_bytes_size(id)));

    cardano_ed25519_signature_unref(&signature);
    cardano_ed25519_public_key_unref(&vkey);
    cardano_vkey_witness_unref(&witness);
    cardano_ed25519_public_key_unref(&public_key);
    cardano_bip32_public_key_unref(&derived_public_key);
  }

  // Cleanup
  cardano_blake2b_hash_unref(&id);
  cardano_bip32_public_key_unref(&account_public_key);
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_sub_transaction, canSignSubTransactionWithBip32SecureKeyHandler)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_bip32_key_handler(&get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_derivation_path_t     path[]           = {
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U },
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 2U, 0U },
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 3U, 0U },
    { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 4U, 0U }
  };

  // Act
  cardano_error_t error = cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, sub_transaction, &path[0], 4, &vkey_witness_set);

  // Assert
  ASSERT_EQ(error, CARDANO_SUCCESS);
  ASSERT_EQ(cardano_vkey_witness_set_get_length(vkey_witness_set), 4);

  cardano_blake2b_hash_t* id = cardano_sub_transaction_get_id(sub_transaction);

  for (size_t i = 0; i < 4; ++i)
  {
    cardano_ed25519_public_key_t* public_key = get_bip32_public_key(key_handler, path[i]);

    expect_witness_signs(vkey_witness_set, i, public_key, VK_WITNESS_KEYS[i], id);

    cardano_ed25519_public_key_unref(&public_key);
  }

  EXPECT_EQ(cardano_sub_transaction_apply_vkey_witnesses(sub_transaction, vkey_witness_set), CARDANO_SUCCESS);

  expect_id_and_body(sub_transaction, SUB_TX_ID, SUB_TX_BODY_CBOR);

  // Cleanup
  cardano_blake2b_hash_unref(&id);
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_sub_transaction, canSignSubTransactionWithADeserializedSecureKeyHandler)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = nullptr;
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_derivation_path_t     path             = { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U };

  byte_t serialized[1024];
  from_hex_to_buffer(SERIALIZED_BIP32_KEY_HANDLER, serialized, strlen(SERIALIZED_BIP32_KEY_HANDLER) / 2);

  ASSERT_EQ(cardano_software_secure_key_handler_deserialize(serialized, strlen(SERIALIZED_BIP32_KEY_HANDLER) / 2, &get_passphrase, &key_handler), CARDANO_SUCCESS);

  // Act
  cardano_error_t error = cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, sub_transaction, &path, 1, &vkey_witness_set);

  // Assert
  ASSERT_EQ(error, CARDANO_SUCCESS);
  ASSERT_EQ(cardano_vkey_witness_set_get_length(vkey_witness_set), 1);

  cardano_blake2b_hash_t*       id         = cardano_sub_transaction_get_id(sub_transaction);
  cardano_ed25519_public_key_t* public_key = get_bip32_public_key(key_handler, path);

  expect_witness_signs(vkey_witness_set, 0, public_key, VK_WITNESS_KEY_0, id);

  // Cleanup
  cardano_ed25519_public_key_unref(&public_key);
  cardano_blake2b_hash_unref(&id);
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_sub_transaction, preservesTheIdAndBodyBytesOfANonCanonicalSubTransaction)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(NON_CANONICAL_SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_bip32_key_handler(&get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_derivation_path_t     path             = { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U };

  // Act
  cardano_error_t error = cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, sub_transaction, &path, 1, &vkey_witness_set);

  // Assert
  ASSERT_EQ(error, CARDANO_SUCCESS);
  EXPECT_EQ(cardano_sub_transaction_apply_vkey_witnesses(sub_transaction, vkey_witness_set), CARDANO_SUCCESS);

  cardano_blake2b_hash_t*       id         = cardano_sub_transaction_get_id(sub_transaction);
  cardano_ed25519_public_key_t* public_key = get_bip32_public_key(key_handler, path);

  expect_witness_signs(vkey_witness_set, 0, public_key, VK_WITNESS_KEY_0, id);
  expect_id_and_body(sub_transaction, NON_CANONICAL_SUB_TX_ID, NON_CANONICAL_SUB_TX_BODY_CBOR);

  // Cleanup
  cardano_ed25519_public_key_unref(&public_key);
  cardano_blake2b_hash_unref(&id);
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_sub_transaction, failsWithInvalidPassword)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_bip32_key_handler(&get_invalid_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_derivation_path_t     path             = { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U };

  // Act
  cardano_error_t error = cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, sub_transaction, &path, 1, &vkey_witness_set);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_INVALID_PASSPHRASE);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_sub_transaction, failsWithWrongPassword)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_bip32_key_handler(&get_wrong_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_derivation_path_t     path             = { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U };

  // Act
  cardano_error_t error = cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, sub_transaction, &path, 1, &vkey_witness_set);

  // Assert
  EXPECT_NE(error, CARDANO_SUCCESS);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_sub_transaction, returnsErrorIfGivenANullPtr)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_bip32_key_handler(&get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_derivation_path_t     path             = { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U };

  // Act & Assert
  EXPECT_EQ(cardano_secure_key_handler_bip32_sign_sub_transaction(nullptr, sub_transaction, &path, 1, &vkey_witness_set), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, nullptr, &path, 1, &vkey_witness_set), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, sub_transaction, nullptr, 1, &vkey_witness_set), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, sub_transaction, &path, 1, nullptr), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_sub_transaction, returnsErrorIfTheKeyHandlerIsAnEd25519KeyHandler)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_ed25519_key_handler(ED25519_PRIVATE_KEY_HEX, &get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_derivation_path_t     path             = { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U };

  // Act
  cardano_error_t error = cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, sub_transaction, &path, 1, &vkey_witness_set);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_NOT_IMPLEMENTED);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_sub_transaction, returnsErrorOnMemoryAllocationFailAroundTheSubTransactionId)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler      = new_bip32_key_handler(&get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_derivation_path_t     path             = { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U };

  for (int i = 0; i < 12; ++i)
  {
    cardano_sub_transaction_t* sub_transaction = new_default_sub_transaction(SUB_TX_CBOR);

    reset_allocators_run_count();
    set_malloc_limit(i);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);

    // Act
    cardano_error_t error = cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, sub_transaction, &path, 1, &vkey_witness_set);

    cardano_set_allocators(malloc, realloc, free);

    // Assert
    EXPECT_NE(error, CARDANO_SUCCESS);
    EXPECT_EQ(vkey_witness_set, nullptr);

    cardano_sub_transaction_unref(&sub_transaction);
  }

  // Cleanup
  reset_allocators_run_count();
  reset_limited_malloc();

  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_bip32_sign_sub_transaction, returnsMemoryAllocationErrorIfSubTransactionIdCannotBeComputed)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_bip32_key_handler(&get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_derivation_path_t     path             = { CARDANO_CIP_1852_PURPOSE_STANDARD, CARDANO_CIP_1852_COIN_TYPE, 0U, 0U, 0U };

  reset_allocators_run_count();
  set_malloc_limit(0);
  cardano_set_allocators(fail_malloc_at_limit, realloc, free);

  // Act
  cardano_error_t error = cardano_secure_key_handler_bip32_sign_sub_transaction(key_handler, sub_transaction, &path, 1, &vkey_witness_set);

  cardano_set_allocators(malloc, realloc, free);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  reset_allocators_run_count();
  reset_limited_malloc();

  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_sub_transaction, canSignSubTransactionWithEd25519ExtendedSecureKeyHandler)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_ed25519_key_handler(ED25519_PRIVATE_KEY_HEX, &get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_ed25519_public_key_t* public_key       = nullptr;

  ASSERT_EQ(cardano_secure_key_handler_ed25519_get_public_key(key_handler, &public_key), CARDANO_SUCCESS);

  // Act
  cardano_error_t error = cardano_secure_key_handler_ed25519_sign_sub_transaction(key_handler, sub_transaction, &vkey_witness_set);

  // Assert
  ASSERT_EQ(error, CARDANO_SUCCESS);
  ASSERT_EQ(cardano_vkey_witness_set_get_length(vkey_witness_set), 1);

  cardano_blake2b_hash_t* id = cardano_sub_transaction_get_id(sub_transaction);

  expect_witness_signs(vkey_witness_set, 0, public_key, ED25519_PUBLIC_KEY_HEX, id);

  EXPECT_EQ(cardano_sub_transaction_apply_vkey_witnesses(sub_transaction, vkey_witness_set), CARDANO_SUCCESS);

  expect_id_and_body(sub_transaction, SUB_TX_ID, SUB_TX_BODY_CBOR);

  // Cleanup
  cardano_blake2b_hash_unref(&id);
  cardano_ed25519_public_key_unref(&public_key);
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_sub_transaction, canSignSubTransactionWithEd25519NormalSecureKeyHandler)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_ed25519_key_handler(ED25519_NOR_PRIVATE_KEY_HEX, &get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_ed25519_public_key_t* public_key       = nullptr;

  ASSERT_EQ(cardano_secure_key_handler_ed25519_get_public_key(key_handler, &public_key), CARDANO_SUCCESS);

  // Act
  cardano_error_t error = cardano_secure_key_handler_ed25519_sign_sub_transaction(key_handler, sub_transaction, &vkey_witness_set);

  // Assert
  ASSERT_EQ(error, CARDANO_SUCCESS);
  ASSERT_EQ(cardano_vkey_witness_set_get_length(vkey_witness_set), 1);

  cardano_blake2b_hash_t* id = cardano_sub_transaction_get_id(sub_transaction);

  expect_witness_signs(vkey_witness_set, 0, public_key, ED25519_NOR_PUBLIC_KEY_HEX, id);

  EXPECT_EQ(cardano_sub_transaction_apply_vkey_witnesses(sub_transaction, vkey_witness_set), CARDANO_SUCCESS);

  expect_id_and_body(sub_transaction, SUB_TX_ID, SUB_TX_BODY_CBOR);

  // Cleanup
  cardano_blake2b_hash_unref(&id);
  cardano_ed25519_public_key_unref(&public_key);
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_sub_transaction, canSignSubTransactionWithADeserializedSecureKeyHandler)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* original_handler = new_ed25519_key_handler(ED25519_PRIVATE_KEY_HEX, &get_passphrase);
  cardano_secure_key_handler_t* key_handler      = nullptr;
  cardano_buffer_t*             serialized       = nullptr;
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_ed25519_public_key_t* public_key       = nullptr;

  ASSERT_EQ(cardano_secure_key_handler_serialize(original_handler, &serialized), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(serialized), cardano_buffer_get_size(serialized), &get_passphrase, &key_handler), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_secure_key_handler_ed25519_get_public_key(key_handler, &public_key), CARDANO_SUCCESS);

  // Act
  cardano_error_t error = cardano_secure_key_handler_ed25519_sign_sub_transaction(key_handler, sub_transaction, &vkey_witness_set);

  // Assert
  ASSERT_EQ(error, CARDANO_SUCCESS);
  ASSERT_EQ(cardano_vkey_witness_set_get_length(vkey_witness_set), 1);

  cardano_blake2b_hash_t* id = cardano_sub_transaction_get_id(sub_transaction);

  expect_witness_signs(vkey_witness_set, 0, public_key, ED25519_PUBLIC_KEY_HEX, id);

  // Cleanup
  cardano_blake2b_hash_unref(&id);
  cardano_ed25519_public_key_unref(&public_key);
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_buffer_unref(&serialized);
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&original_handler);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_sub_transaction, preservesTheIdAndBodyBytesOfANonCanonicalSubTransaction)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(NON_CANONICAL_SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_ed25519_key_handler(ED25519_PRIVATE_KEY_HEX, &get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;
  cardano_ed25519_public_key_t* public_key       = nullptr;

  ASSERT_EQ(cardano_secure_key_handler_ed25519_get_public_key(key_handler, &public_key), CARDANO_SUCCESS);

  // Act
  cardano_error_t error = cardano_secure_key_handler_ed25519_sign_sub_transaction(key_handler, sub_transaction, &vkey_witness_set);

  // Assert
  ASSERT_EQ(error, CARDANO_SUCCESS);
  EXPECT_EQ(cardano_sub_transaction_apply_vkey_witnesses(sub_transaction, vkey_witness_set), CARDANO_SUCCESS);

  cardano_blake2b_hash_t* id = cardano_sub_transaction_get_id(sub_transaction);

  expect_witness_signs(vkey_witness_set, 0, public_key, ED25519_PUBLIC_KEY_HEX, id);
  expect_id_and_body(sub_transaction, NON_CANONICAL_SUB_TX_ID, NON_CANONICAL_SUB_TX_BODY_CBOR);

  // Cleanup
  cardano_blake2b_hash_unref(&id);
  cardano_ed25519_public_key_unref(&public_key);
  cardano_vkey_witness_set_unref(&vkey_witness_set);
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_sub_transaction, failsWhenPasswordIsInvalid)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_ed25519_key_handler(ED25519_PRIVATE_KEY_HEX, &get_invalid_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;

  // Act
  cardano_error_t error = cardano_secure_key_handler_ed25519_sign_sub_transaction(key_handler, sub_transaction, &vkey_witness_set);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_INVALID_PASSPHRASE);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_sub_transaction, failsWithWrongPassword)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_ed25519_key_handler(ED25519_PRIVATE_KEY_HEX, &get_wrong_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;

  // Act
  cardano_error_t error = cardano_secure_key_handler_ed25519_sign_sub_transaction(key_handler, sub_transaction, &vkey_witness_set);

  // Assert
  EXPECT_NE(error, CARDANO_SUCCESS);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_sub_transaction, returnsErrorIfGivenANullPtr)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_ed25519_key_handler(ED25519_PRIVATE_KEY_HEX, &get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;

  // Act & Assert
  EXPECT_EQ(cardano_secure_key_handler_ed25519_sign_sub_transaction(nullptr, sub_transaction, &vkey_witness_set), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(cardano_secure_key_handler_ed25519_sign_sub_transaction(key_handler, nullptr, &vkey_witness_set), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(cardano_secure_key_handler_ed25519_sign_sub_transaction(key_handler, sub_transaction, nullptr), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_sub_transaction, returnsErrorIfTheKeyHandlerIsABip32KeyHandler)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_bip32_key_handler(&get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;

  // Act
  cardano_error_t error = cardano_secure_key_handler_ed25519_sign_sub_transaction(key_handler, sub_transaction, &vkey_witness_set);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_NOT_IMPLEMENTED);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_sub_transaction, returnsErrorOnMemoryAllocationFail)
{
  // Arrange
  cardano_secure_key_handler_t* key_handler      = new_ed25519_key_handler(ED25519_PRIVATE_KEY_HEX, &get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;

  for (int i = 0; i < 24; ++i)
  {
    cardano_sub_transaction_t* sub_transaction = new_default_sub_transaction(SUB_TX_CBOR);

    reset_allocators_run_count();
    set_malloc_limit(i);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);

    // Act
    cardano_error_t error = cardano_secure_key_handler_ed25519_sign_sub_transaction(key_handler, sub_transaction, &vkey_witness_set);

    cardano_set_allocators(malloc, realloc, free);

    // Assert
    EXPECT_NE(error, CARDANO_SUCCESS);
    EXPECT_EQ(vkey_witness_set, nullptr);

    cardano_sub_transaction_unref(&sub_transaction);
  }

  // Cleanup
  reset_allocators_run_count();
  reset_limited_malloc();

  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_ed25519_sign_sub_transaction, returnsMemoryAllocationErrorIfSubTransactionIdCannotBeComputed)
{
  // Arrange
  cardano_sub_transaction_t*    sub_transaction  = new_default_sub_transaction(SUB_TX_CBOR);
  cardano_secure_key_handler_t* key_handler      = new_ed25519_key_handler(ED25519_PRIVATE_KEY_HEX, &get_passphrase);
  cardano_vkey_witness_set_t*   vkey_witness_set = nullptr;

  reset_allocators_run_count();
  set_malloc_limit(0);
  cardano_set_allocators(fail_malloc_at_limit, realloc, free);

  // Act
  cardano_error_t error = cardano_secure_key_handler_ed25519_sign_sub_transaction(key_handler, sub_transaction, &vkey_witness_set);

  cardano_set_allocators(malloc, realloc, free);

  // Assert
  EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);
  EXPECT_EQ(vkey_witness_set, nullptr);

  // Cleanup
  reset_allocators_run_count();
  reset_limited_malloc();

  cardano_sub_transaction_unref(&sub_transaction);
  cardano_secure_key_handler_unref(&key_handler);
}

TEST(cardano_software_secure_key_handler_new_with_bip39_passphrase, derivesSignsAndRoundTripsRootBackedWallet)
{
  byte_t entropy[32];
  from_hex_to_buffer(ENTROPY_BYTES, entropy, sizeof(entropy));
  const byte_t                  derivation[] = { 'r', 'e', 'c', 'o', 'v', 'e', 'r', 'y', 0, 'x' };
  cardano_secure_key_handler_t* handler      = nullptr;
  ASSERT_EQ(cardano_software_secure_key_handler_new_with_bip39_passphrase(entropy, sizeof(entropy), derivation, sizeof(derivation), (const byte_t*)PASSWORD, strlen(PASSWORD), get_passphrase, &handler), CARDANO_SUCCESS);
  cardano_buffer_t* buffer = nullptr;
  ASSERT_EQ(cardano_secure_key_handler_serialize(handler, &buffer), CARDANO_SUCCESS);
  EXPECT_EQ(cardano_buffer_get_data(buffer)[4], 2U);
  cardano_secure_key_handler_unref(&handler);
  ASSERT_EQ(cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), get_passphrase, &handler), CARDANO_SUCCESS);

  // Independent low-level derivation must match the handler's account and signatures.
  cardano_bip32_private_key_t* root      = nullptr;
  cardano_bip32_private_key_t* account   = nullptr;
  cardano_bip32_public_key_t*  expected  = nullptr;
  cardano_bip32_public_key_t*  observed  = nullptr;
  const uint32_t               indices[] = { cardano_bip32_harden(1852), cardano_bip32_harden(1815), cardano_bip32_harden(0) };
  ASSERT_EQ(cardano_bip32_private_key_from_bip39_entropy(derivation, sizeof(derivation), entropy, sizeof(entropy), &root), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_bip32_private_key_derive(root, indices, 3, &account), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_bip32_private_key_get_public_key(account, &expected), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_secure_key_handler_bip32_get_extended_account_public_key(handler, { 1852, 1815, 0 }, &observed), CARDANO_SUCCESS);
  char expected_hex[129] = { 0 }, observed_hex[129] = { 0 };
  ASSERT_EQ(cardano_bip32_public_key_to_hex(expected, expected_hex, sizeof(expected_hex)), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_bip32_public_key_to_hex(observed, observed_hex, sizeof(observed_hex)), CARDANO_SUCCESS);
  EXPECT_STREQ(expected_hex, observed_hex);
  EXPECT_STRNE(observed_hex, EXTENDED_ACCOUNT_0_PUB_KEY);

  const uint32_t                child_indices[] = { 0, 0 };
  cardano_bip32_public_key_t*   child           = nullptr;
  cardano_ed25519_public_key_t* public_key      = nullptr;
  ASSERT_EQ(cardano_bip32_public_key_derive(expected, child_indices, 2, &child), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_bip32_public_key_to_ed25519_key(child, &public_key), CARDANO_SUCCESS);
  char public_hex[65] = { 0 };
  ASSERT_EQ(cardano_ed25519_public_key_to_hex(public_key, public_hex, sizeof(public_hex)), CARDANO_SUCCESS);
  const cardano_derivation_path_t path   = { 1852, 1815, 0, 0, 0 };
  cardano_transaction_t*          tx     = nullptr;
  cardano_cbor_reader_t*          reader = cardano_cbor_reader_from_hex(TX_CBOR, strlen(TX_CBOR));
  ASSERT_EQ(cardano_transaction_from_cbor(reader, &tx), CARDANO_SUCCESS);
  cardano_vkey_witness_set_t* witnesses = nullptr;
  ASSERT_EQ(cardano_secure_key_handler_bip32_sign_transaction(handler, tx, &path, 1, &witnesses), CARDANO_SUCCESS);
  cardano_blake2b_hash_t* id = cardano_transaction_get_id(tx);
  expect_witness_signs(witnesses, 0, public_key, public_hex, id);
  cardano_blake2b_hash_unref(&id);
  cardano_vkey_witness_set_unref(&witnesses);

  const byte_t                  message[]   = { 0, 42, 0 };
  cardano_ed25519_public_key_t* signed_key  = nullptr;
  cardano_ed25519_signature_t*  signed_data = nullptr;
  ASSERT_EQ(cardano_secure_key_handler_sign_data(handler, message, sizeof(message), &path, &signed_key, &signed_data), CARDANO_SUCCESS);
  char signed_hex[65] = { 0 };
  ASSERT_EQ(cardano_ed25519_public_key_to_hex(signed_key, signed_hex, sizeof(signed_hex)), CARDANO_SUCCESS);
  EXPECT_STREQ(signed_hex, public_hex);
  EXPECT_TRUE(cardano_ed25519_public_verify(signed_key, signed_data, message, sizeof(message)));
  cardano_ed25519_signature_unref(&signed_data);
  cardano_ed25519_public_key_unref(&signed_key);

  auto* sub = new_default_sub_transaction(SUB_TX_CBOR);
  ASSERT_EQ(cardano_secure_key_handler_bip32_sign_sub_transaction(handler, sub, &path, 1, &witnesses), CARDANO_SUCCESS);
  id = cardano_sub_transaction_get_id(sub);
  expect_witness_signs(witnesses, 0, public_key, public_hex, id);
  cardano_blake2b_hash_unref(&id);
  cardano_vkey_witness_set_unref(&witnesses);

  cardano_secure_key_handler_t* wrong = nullptr;
  ASSERT_EQ(cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), get_invalid_passphrase, &wrong), CARDANO_SUCCESS);
  cardano_bip32_public_key_t* rejected = nullptr;
  EXPECT_EQ(cardano_secure_key_handler_bip32_get_extended_account_public_key(wrong, { 1852, 1815, 0 }, &rejected), CARDANO_ERROR_INVALID_PASSPHRASE);
  EXPECT_EQ(rejected, nullptr);
  // Version 2 is exclusively BIP32; reject the type before attempting decryption.
  cardano_buffer_get_data(buffer)[5]    = (byte_t)CARDANO_SECURE_KEY_HANDLER_TYPE_ED25519;
  cardano_secure_key_handler_t* invalid = nullptr;
  EXPECT_EQ(cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(buffer), cardano_buffer_get_size(buffer), get_passphrase, &invalid), CARDANO_ERROR_DECODING);
  EXPECT_EQ(invalid, nullptr);

  cardano_secure_key_handler_unref(&wrong);
  cardano_secure_key_handler_unref(&handler);
  cardano_bip32_private_key_unref(&root);
  cardano_bip32_private_key_unref(&account);
  cardano_bip32_public_key_unref(&expected);
  cardano_bip32_public_key_unref(&observed);
  cardano_bip32_public_key_unref(&child);
  cardano_ed25519_public_key_unref(&public_key);
  cardano_buffer_unref(&buffer);
  cardano_cbor_reader_unref(&reader);
  cardano_transaction_unref(&tx);
  cardano_sub_transaction_unref(&sub);
}

TEST(cardano_software_secure_key_handler_new_with_bip39_passphrase, emptyDerivationMatchesLegacyAndPreservesVersionOne)
{
  byte_t entropy[32];
  from_hex_to_buffer(ENTROPY_BYTES, entropy, sizeof(entropy));
  cardano_secure_key_handler_t* handler = nullptr;
  ASSERT_EQ(cardano_software_secure_key_handler_new_with_bip39_passphrase(entropy, sizeof(entropy), nullptr, 0, (const byte_t*)PASSWORD, strlen(PASSWORD), get_passphrase, &handler), CARDANO_SUCCESS);
  cardano_bip32_public_key_t* key = nullptr;
  ASSERT_EQ(cardano_secure_key_handler_bip32_get_extended_account_public_key(handler, { 1852, 1815, 0 }, &key), CARDANO_SUCCESS);
  char hex[129] = { 0 };
  ASSERT_EQ(cardano_bip32_public_key_to_hex(key, hex, sizeof(hex)), CARDANO_SUCCESS);
  EXPECT_STREQ(hex, EXTENDED_ACCOUNT_0_PUB_KEY);
  cardano_bip32_public_key_unref(&key);
  cardano_secure_key_handler_unref(&handler);
  byte_t serialized[256];
  from_hex_to_buffer(SERIALIZED_BIP32_KEY_HANDLER, serialized, strlen(SERIALIZED_BIP32_KEY_HANDLER) / 2U);
  ASSERT_EQ(cardano_software_secure_key_handler_deserialize(serialized, strlen(SERIALIZED_BIP32_KEY_HANDLER) / 2U, get_passphrase, &handler), CARDANO_SUCCESS);
  cardano_buffer_t* buffer = nullptr;
  ASSERT_EQ(cardano_secure_key_handler_serialize(handler, &buffer), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_buffer_get_size(buffer), strlen(SERIALIZED_BIP32_KEY_HANDLER) / 2U);
  EXPECT_EQ(memcmp(cardano_buffer_get_data(buffer), serialized, cardano_buffer_get_size(buffer)), 0);
  cardano_buffer_unref(&buffer);
  cardano_secure_key_handler_unref(&handler);
}

TEST(cardano_software_secure_key_handler_new_with_bip39_passphrase, rejectsAnEnvelopeRelabelledAsTheOtherVersion)
{
  const byte_t entropy[32] = { 7 };

  for (const bool root_backed: { true, false })
  {
    cardano_secure_key_handler_t* handler = nullptr;
    ASSERT_EQ(
      root_backed
        ? cardano_software_secure_key_handler_new_with_bip39_passphrase(entropy, sizeof(entropy), (const byte_t*)"test", 4, (const byte_t*)PASSWORD, strlen(PASSWORD), get_passphrase, &handler)
        : cardano_software_secure_key_handler_new(entropy, sizeof(entropy), (const byte_t*)PASSWORD, strlen(PASSWORD), get_passphrase, &handler),
      CARDANO_SUCCESS);

    cardano_buffer_t* envelope = nullptr;
    ASSERT_EQ(cardano_secure_key_handler_serialize(handler, &envelope), CARDANO_SUCCESS);

    // Change the version and repair the checksum, which is the last four bytes.
    byte_t*      bytes = cardano_buffer_get_data(envelope);
    const size_t size  = cardano_buffer_get_size(envelope);
    ASSERT_EQ(bytes[4], root_backed ? 2 : 1);
    bytes[4] = root_backed ? 1 : 2;

    const uint32_t checksum = cardano_checksum_crc32(bytes, size - 4U);
    for (size_t i = 0U; i < 4U; ++i)
    {
      bytes[size - 4U + i] = static_cast<byte_t>(checksum >> (24U - (8U * i)));
    }

    cardano_secure_key_handler_t* restored = nullptr;
    EXPECT_EQ(cardano_software_secure_key_handler_deserialize(bytes, size, get_passphrase, &restored), CARDANO_ERROR_DECODING);
    EXPECT_EQ(restored, nullptr);

    // The same envelope labelled as an Ed25519 key.
    bytes[4]                        = 1;
    bytes[5]                        = (byte_t)CARDANO_SECURE_KEY_HANDLER_TYPE_ED25519;
    const uint32_t ed25519_checksum = cardano_checksum_crc32(bytes, size - 4U);
    for (size_t i = 0U; i < 4U; ++i)
    {
      bytes[size - 4U + i] = static_cast<byte_t>(ed25519_checksum >> (24U - (8U * i)));
    }
    if (root_backed)
    {
      EXPECT_EQ(cardano_software_secure_key_handler_deserialize(bytes, size, get_passphrase, &restored), CARDANO_ERROR_DECODING);
      EXPECT_EQ(restored, nullptr);
    }

    cardano_secure_key_handler_unref(&restored);
    cardano_buffer_unref(&envelope);
    cardano_secure_key_handler_unref(&handler);
  }
}

TEST(cardano_software_secure_key_handler_new, rejectsEntropyOfTheSizeOfARootKey)
{
  const byte_t entropy[97] = { 7 };

  for (const size_t size: { 16U, 32U, 64U, 95U, 96U, 97U })
  {
    cardano_secure_key_handler_t* handler  = nullptr;
    cardano_secure_key_handler_t* restored = nullptr;
    cardano_buffer_t*             envelope = nullptr;
    const cardano_error_t         error    = cardano_software_secure_key_handler_new(entropy, size, (const byte_t*)PASSWORD, strlen(PASSWORD), get_passphrase, &handler);

    if (size == 96U)
    {
      EXPECT_EQ(error, CARDANO_ERROR_INVALID_ARGUMENT);
      EXPECT_EQ(handler, nullptr);
      continue;
    }

    ASSERT_EQ(error, CARDANO_SUCCESS) << size;
    ASSERT_EQ(cardano_secure_key_handler_serialize(handler, &envelope), CARDANO_SUCCESS);
    EXPECT_EQ(cardano_software_secure_key_handler_deserialize(cardano_buffer_get_data(envelope), cardano_buffer_get_size(envelope), get_passphrase, &restored), CARDANO_SUCCESS) << size;

    cardano_secure_key_handler_unref(&restored);
    cardano_buffer_unref(&envelope);
    cardano_secure_key_handler_unref(&handler);
  }
}

TEST(cardano_software_secure_key_handler_new_with_bip39_passphrase, validatesInputsAndRollsBackAllocationFailures)
{
  byte_t                        entropy[32] = { 0 };
  cardano_secure_key_handler_t* handler     = nullptr;
  EXPECT_EQ(cardano_software_secure_key_handler_new_with_bip39_passphrase(entropy, 17, nullptr, 0, (const byte_t*)PASSWORD, strlen(PASSWORD), get_passphrase, &handler), CARDANO_ERROR_INVALID_ARGUMENT);
  EXPECT_EQ(cardano_software_secure_key_handler_new_with_bip39_passphrase(entropy, 32, nullptr, 1, (const byte_t*)PASSWORD, strlen(PASSWORD), get_passphrase, &handler), CARDANO_ERROR_POINTER_IS_NULL);
  EXPECT_EQ(cardano_software_secure_key_handler_new_with_bip39_passphrase(entropy, 32, nullptr, 0, (const byte_t*)PASSWORD, strlen(PASSWORD), get_passphrase, nullptr), CARDANO_ERROR_POINTER_IS_NULL);
  bool succeeded = false;
  for (int limit = 0; limit < 40 && !succeeded; ++limit)
  {
    reset_allocators_run_count();
    set_malloc_limit(limit);
    cardano_set_allocators(fail_malloc_at_limit, realloc, free);
    const auto error = cardano_software_secure_key_handler_new_with_bip39_passphrase(entropy, sizeof(entropy), (const byte_t*)"test", 4, (const byte_t*)PASSWORD, strlen(PASSWORD), get_passphrase, &handler);
    cardano_set_allocators(malloc, realloc, free);
    reset_limited_malloc();
    if (error == CARDANO_SUCCESS)
    {
      succeeded = true;
    }
    else
    {
      EXPECT_EQ(error, CARDANO_ERROR_MEMORY_ALLOCATION_FAILED);
      EXPECT_EQ(handler, nullptr);
    }
    cardano_secure_key_handler_unref(&handler);
  }
  EXPECT_TRUE(succeeded);
}

TEST(cardano_software_secure_key_handler_sign_data, signsExactBytesWithEd25519AndBip32)
{
  const byte_t message[] = { 0, 1, 2, 0, 255 };

  for (const char* key_hex: { ED25519_NOR_PRIVATE_KEY_HEX, ED25519_PRIVATE_KEY_HEX })
  {
    cardano_secure_key_handler_t* handler    = new_ed25519_key_handler(key_hex, get_passphrase);
    cardano_ed25519_public_key_t* public_key = nullptr;
    cardano_ed25519_signature_t*  signature  = nullptr;

    ASSERT_EQ(cardano_secure_key_handler_sign_data(handler, message, sizeof(message), nullptr, &public_key, &signature), CARDANO_SUCCESS);
    ASSERT_NE(public_key, nullptr);
    ASSERT_NE(signature, nullptr);
    EXPECT_TRUE(cardano_ed25519_public_verify(public_key, signature, message, sizeof(message)));
    EXPECT_FALSE(cardano_ed25519_public_verify(public_key, signature, message, sizeof(message) - 1));
    char public_hex[65] = { 0 };
    ASSERT_EQ(cardano_ed25519_public_key_to_hex(public_key, public_hex, sizeof(public_hex)), CARDANO_SUCCESS);
    EXPECT_STREQ(public_hex, strlen(key_hex) == 64 ? ED25519_NOR_PUBLIC_KEY_HEX : ED25519_PUBLIC_KEY_HEX);

    cardano_ed25519_public_key_unref(&public_key);
    cardano_ed25519_signature_unref(&signature);
    ASSERT_EQ(cardano_secure_key_handler_sign_data(handler, message, 0, nullptr, &public_key, &signature), CARDANO_SUCCESS);
    EXPECT_TRUE(cardano_ed25519_public_verify(public_key, signature, message, 0));

    cardano_ed25519_public_key_unref(&public_key);
    cardano_ed25519_signature_unref(&signature);
    cardano_secure_key_handler_unref(&handler);
  }

  cardano_secure_key_handler_t*   handler    = new_bip32_key_handler(get_passphrase);
  const cardano_derivation_path_t path       = { 1852, 1815, 0, 0, 0 };
  cardano_ed25519_public_key_t*   public_key = nullptr;
  cardano_ed25519_signature_t*    signature  = nullptr;

  ASSERT_EQ(cardano_secure_key_handler_sign_data(handler, message, sizeof(message), &path, &public_key, &signature), CARDANO_SUCCESS);
  EXPECT_TRUE(cardano_ed25519_public_verify(public_key, signature, message, sizeof(message)));
  char public_hex[65] = { 0 };
  ASSERT_EQ(cardano_ed25519_public_key_to_hex(public_key, public_hex, sizeof(public_hex)), CARDANO_SUCCESS);
  EXPECT_STREQ(public_hex, VK_WITNESS_KEY_0);

  cardano_ed25519_public_key_unref(&public_key);
  cardano_ed25519_signature_unref(&signature);

  const cardano_derivation_path_t next_path = { 1852, 1815, 0, 0, 1 };
  ASSERT_EQ(cardano_secure_key_handler_sign_data(handler, message, sizeof(message), &next_path, &public_key, &signature), CARDANO_SUCCESS);
  ASSERT_EQ(cardano_ed25519_public_key_to_hex(public_key, public_hex, sizeof(public_hex)), CARDANO_SUCCESS);
  EXPECT_STRNE(public_hex, VK_WITNESS_KEY_0);
  EXPECT_TRUE(cardano_ed25519_public_verify(public_key, signature, message, sizeof(message)));

  cardano_ed25519_public_key_unref(&public_key);
  cardano_ed25519_signature_unref(&signature);
  cardano_secure_key_handler_unref(&handler);
}

TEST(cardano_software_secure_key_handler_sign_data, rejectsInvalidPathsAndPasswords)
{
  const byte_t                    message[]  = { 7 };
  cardano_ed25519_public_key_t*   public_key = nullptr;
  cardano_ed25519_signature_t*    signature  = nullptr;
  const cardano_derivation_path_t path       = { 1852, 1815, 0, 0, 0 };
  const cardano_derivation_path_t too_large  = { 1852, 1815, 0, 0, 0x80000000ULL };

  cardano_secure_key_handler_t* ed25519 = new_ed25519_key_handler(ED25519_NOR_PRIVATE_KEY_HEX, get_passphrase);
  EXPECT_EQ(cardano_secure_key_handler_sign_data(ed25519, message, sizeof(message), &path, &public_key, &signature), CARDANO_ERROR_INVALID_ARGUMENT);
  EXPECT_EQ(cardano_secure_key_handler_sign_data(ed25519, nullptr, sizeof(message), nullptr, &public_key, &signature), CARDANO_ERROR_POINTER_IS_NULL);
  cardano_secure_key_handler_unref(&ed25519);

  cardano_secure_key_handler_t* bip32 = new_bip32_key_handler(get_passphrase);
  EXPECT_EQ(cardano_secure_key_handler_sign_data(bip32, message, sizeof(message), nullptr, &public_key, &signature), CARDANO_ERROR_INVALID_ARGUMENT);
  EXPECT_EQ(cardano_secure_key_handler_sign_data(bip32, message, sizeof(message), &too_large, &public_key, &signature), CARDANO_ERROR_INVALID_ARGUMENT);
  EXPECT_EQ(public_key, nullptr);
  EXPECT_EQ(signature, nullptr);
  cardano_secure_key_handler_unref(&bip32);

  cardano_secure_key_handler_t* wrong = new_bip32_key_handler(get_invalid_passphrase);
  EXPECT_EQ(cardano_secure_key_handler_sign_data(wrong, message, sizeof(message), &path, &public_key, &signature), CARDANO_ERROR_INVALID_PASSPHRASE);
  EXPECT_EQ(public_key, nullptr);
  EXPECT_EQ(signature, nullptr);
  cardano_secure_key_handler_unref(&wrong);
}
