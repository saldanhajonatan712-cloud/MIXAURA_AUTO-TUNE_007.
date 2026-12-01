#pragma once
// ============================================================================
//  MIX AURA - configuracao do licenciamento (preencha ANTES de compilar)
//  Somente dados PUBLICOS ficam aqui. A chave privada fica apenas no servidor.
// ============================================================================
namespace LicenseConfig
{
// Endpoint base do servidor de licencas (HTTPS). Formato:
//   https://workflows.zite.com/public/<ID_DO_APP>/api/
// O ID do app Mix Aura no Zite e "dj9qhhmm8u". O app precisa estar PUBLICADO.
inline constexpr const char* kServerBase = "https://workflows.zite.com/public/dj9qhhmm8u/api/";

// Modulo RSA-3072 PUBLICO em hexadecimal (768 caracteres para RSA-3072), gerado no painel
// /admin -> "Gerar chaves RSA". Enquanto estiver vazio, o plugin informa
// "licenciamento nao configurado" e NAO ativa nenhuma licenca.
inline constexpr const char* kPublicModulusHex = "";
inline constexpr const char* kPublicExponentHex = "10001";

inline constexpr const char* kProductFolder = "MixAura";
} // namespace LicenseConfig
