// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
using TRFactory=void*(*)(const char*,int*);
struct TRBinding {
    void *server,*engine;
    unsigned serverSize,engineSize;
    void *game,*clients,*sv,*tables;
    bool gameForward,engineForward;
};
const char *TR251_Bind(const char*,TRFactory,TRFactory,TRBinding&,
    const char *gameHash="6c543884961f87b8a86cebfc980eabc8501b63387397f1ee583d9e32cecc9950",
    const char *engineHash="d451800729322f25bfc65d58a408edb4f4243a8ea8c26fabccbba4bc7ecc1db3");
const char *TR251_Preflight(const TRBinding&);
const char *TR251_EngineStart(const TRBinding&);

class ConCommandBase;
ConCommandBase *TR251_Command(TRFactory,int);
bool TR251_Registered(ConCommandBase *);
bool TR251_Matches(int,bool);
bool TR251_Stock(int,int,int);
void TR251_ResetTable();
