.. Copyright 2026 Biglup Labs
.. SPDX-License-Identifier: Apache-2.0

Standalone Script Evaluation
============================

Evaluation requires explicit ledger cost parameters, language and protocol version.
Data arguments are applied in list order. This API does not construct a transaction
context or establish that a transaction is valid.

A successful host call returns an owned result even when the script fails or
exhausts its budget. Release it with ``cardano_script_evaluation_unref``. Result
CBOR encoding can fail for values that have no flat representation.

.. doxygentypedef:: cardano_script_evaluation_t

.. doxygenenum:: cardano_script_evaluation_status_t

.. doxygenfunction:: cardano_script_evaluate

.. doxygenfunction:: cardano_script_evaluation_get_status

.. doxygenfunction:: cardano_script_evaluation_get_spent

.. doxygenfunction:: cardano_script_evaluation_to_cbor

.. doxygenfunction:: cardano_script_evaluation_ref

.. doxygenfunction:: cardano_script_evaluation_unref

.. doxygenfunction:: cardano_script_evaluation_refcount
