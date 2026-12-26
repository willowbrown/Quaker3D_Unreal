// The online server list (see ServerList/README.md). A host that chose to be listed checks in every 30 seconds; the Multiplayer menu reads the list.
#include "Q3GameMode.h"
#include "Q3Player.h"
#include "EngineUtils.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"

// -serverlist=URL wins over [Quaker3D] ServerListUrl in DefaultGame.ini; empty means the list has not been set up
FString AQ3GameMode::ServerListUrl()
{
	FString Url;
	if (!FParse::Value(FCommandLine::Get(), TEXT("serverlist="), Url)) GConfig->GetString(TEXT("Quaker3D"), TEXT("ServerListUrl"), Url, GGameIni);
	while (Url.EndsWith(TEXT("/"))) Url.LeftChopInline(1);
	return Url;
}

static TSharedRef<IHttpRequest, ESPMode::ThreadSafe> ListRequest(const FString& Url, const TCHAR* Verb)
{
	auto Req = FHttpModule::Get().CreateRequest();
	Req->SetURL(Url); Req->SetVerb(Verb); Req->SetTimeout(8.f);
	Req->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	return Req;
}

void AQ3GameMode::OnlineAnnounce()
{
	const FString Url = ServerListUrl();
	if (Url.IsEmpty()) return;
	int32 N = 0; for (TActorIterator<AQ3Player> It(GetWorld()); It; ++It) N++;
	FString Name; FParse::Value(FCommandLine::Get(), TEXT("servername="), Name);
	Name = Name.Replace(TEXT("\""), TEXT("")).Replace(TEXT("\\"), TEXT("")).Left(32);
	const int32 Port = GetWorld()->URL.Port;
	const FString Ip = PublicIp.IsEmpty() ? FString() : FString::Printf(TEXT(",\"ip\":\"%s\""), *PublicIp);
	auto Req = ListRequest(Url + TEXT("/servers"), TEXT("POST"));
	Req->SetContentAsString(FString::Printf(TEXT("{\"port\":%d,\"kind\":%d,\"players\":%d,\"name\":\"%s\"%s}"), Port, GameKind, N, *Name, *Ip));
	ListedPort = Port;
	TWeakObjectPtr<AQ3GameMode> Self(this);
	Req->OnProcessRequestComplete().BindLambda([Self](FHttpRequestPtr, FHttpResponsePtr Res, bool bOk)
	{
		if (!Self.IsValid()) return;
		const int32 Code = bOk && Res.IsValid() ? Res->GetResponseCode() : 0;
		if (Code == 422 && Self->PublicIp.IsEmpty()) Self->FindPublicIp();          // we reached the list over IPv6: it needs our IPv4 address
		else if (Code != 200) { UE_LOG(LogTemp, Warning, TEXT("Q3 server list: check-in failed (%d)"), Code); }
		else if (!Self->bListed) { Self->bListed = true; UE_LOG(LogTemp, Display, TEXT("Q3 server list: listed")); }
	});
	Req->ProcessRequest();
}

void AQ3GameMode::FindPublicIp()
{
	auto Req = ListRequest(TEXT("https://api.ipify.org"), TEXT("GET"));              // answers over IPv4 only
	TWeakObjectPtr<AQ3GameMode> Self(this);
	Req->OnProcessRequestComplete().BindLambda([Self](FHttpRequestPtr, FHttpResponsePtr Res, bool bOk)
	{
		if (!Self.IsValid() || !bOk || !Res.IsValid() || Res->GetResponseCode() != 200) return;
		Self->PublicIp = Res->GetContentAsString().TrimStartAndEnd().Left(15);
		Self->OnlineAnnounce();
	});
	Req->ProcessRequest();
}

// called when a listed host stops; if it never arrives the entry times out by itself
void AQ3GameMode::OnlineRemove()
{
	const FString Url = ServerListUrl();
	if (ListedPort == 0 || Url.IsEmpty()) return;
	auto Req = ListRequest(Url + TEXT("/servers"), TEXT("DELETE"));
	const FString Ip = PublicIp.IsEmpty() ? FString() : FString::Printf(TEXT(",\"ip\":\"%s\""), *PublicIp);
	Req->SetContentAsString(FString::Printf(TEXT("{\"port\":%d%s}"), ListedPort, *Ip));
	Req->ProcessRequest();
	ListedPort = 0; bListed = false;
}

void AQ3GameMode::OnlineSearch()
{
	OnlineGames.Reset();
	const FString Url = ServerListUrl();
	if (Url.IsEmpty()) { OnlineStatus = TEXT("Online list not set up yet."); return; }
	OnlineStatus = TEXT("Looking for online servers ...");
	auto Req = ListRequest(Url + TEXT("/servers"), TEXT("GET"));
	TWeakObjectPtr<AQ3GameMode> Self(this);
	const int32 Ask = ++SearchSeq;
	Req->OnProcessRequestComplete().BindLambda([Self, Ask](FHttpRequestPtr, FHttpResponsePtr Res, bool bOk)
	{
		if (!Self.IsValid() || Self->SearchSeq != Ask) return;
		TSharedPtr<FJsonObject> Root; const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		if (!bOk || !Res.IsValid() || Res->GetResponseCode() != 200 || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Res->GetContentAsString()), Root)
			|| !Root.IsValid() || !Root->TryGetArrayField(TEXT("servers"), List))
		{ Self->OnlineStatus = TEXT("Could not reach the online list."); return; }
		Self->OnlineGames.Reset();
		for (const auto& V : *List)
		{
			const TSharedPtr<FJsonObject>* O = nullptr; FLanGame G;
			if (!V->TryGetObject(O) || !(*O)->TryGetStringField(TEXT("address"), G.Address)) continue;
			(*O)->TryGetStringField(TEXT("name"), G.Name); (*O)->TryGetNumberField(TEXT("kind"), G.Kind); (*O)->TryGetNumberField(TEXT("players"), G.Players);
			G.bOnline = true; G.Name.LeftInline(32);
			Self->OnlineGames.Add(G);
		}
		Self->OnlineStatus.Empty();
		UE_LOG(LogTemp, Display, TEXT("Q3 server list: %d online"), Self->OnlineGames.Num());
		for (const FLanGame& G : Self->OnlineGames) UE_LOG(LogTemp, Display, TEXT("Q3 server list:   %s kind=%d players=%d %s"), *G.Address, G.Kind, G.Players, *G.Name);
	});
	Req->ProcessRequest();
}
