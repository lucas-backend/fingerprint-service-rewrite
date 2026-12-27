#pragma once

#include <ScanResult.h>

// Menerjemahkan balasan backend limen menjadi ScanResult.
//
//   httpStatus  kode HTTP, atau nilai negatif dari HTTPClient bila gagal
//   body        isi balasan; boleh string kosong
//
// Bentuk balasan sukses: {"data":{"matched":true,"fullName":"..."},"meta":{...}}
ScanResult parseIdentifyResult(int httpStatus, const char *body);
