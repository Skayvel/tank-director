// SPDX-License-Identifier: GPL-3.0-or-later
void Start(bool quick){
    TR_RockMotion clear;
    clear.sampleTick=-1; clear.type=-1;
    g_RockMotion[body]=clear;
    eye[0]=0.0;eye[1]=0.0;eye[2]=0.0;
    virtualTime+=4.0;
    g_fTankQuickAlignUntil[body]=0.0;
    g_bQuickRockViewInit[body]=false;
    g_iTankQuickTargetUid[body]=101;
    g_bQuickFirstRockThrow[body]=quick;
    TR_BeginRockActivation(body);
    g_RockMotion[body].activating=false;
    TR_ConfirmRockWindup(body,virtualTime);
    g_fTankPendingActivation[body]=virtualTime;
}
void PassLaunch(int tank,float v[3]){
    float pos[3],angle[3],rot[3],save[3];
    save=v;pos[0]=3.0;angle[1]=-61.0;rot[2]=0.75;
    Check(L4D_TankRock_OnRelease(tank,701,pos,angle,v,rot)==Plugin_Continue);
    Check(v[0]==save[0] && v[1]==save[1] && v[2]==save[2] && pos[0]==3.0 && angle[1]==-61.0 && rot[2]==0.75);
    Dump3(v);
}
public int main(){
    g_cvTankThrowForce=CV(1,800.0);g_cvTankThrowLeadFactor=CV(2,0.5);
    g_cvTankThrowLoftRate=CV(3,0.01);g_cvTankThrowMaxLoft=CV(4,30.0);
    g_cvRockTypes=CV(5,15.0);g_cvRockNoTurn=CV(6,0.0);g_cvRockAfterDelay=CV(7,0.35);
    g_cvRockForceScale=CV(8,1.0);g_cvRockEnabled=CV(9,1.0);g_cvRockKeepLoft=CV(10,1.0);
    for(int j=0;j<4;j++)g_cvRockView[j]=CV(11+j,0.0);
    g_cvRockRecovery=CV(15,0.75);
    for(int i=0;i<3;i++){
        body=i==0?2:(i==1?37:255);
        for(int rate=0;rate<2;rate++){
            deltaTime=rate?0.01:1.0/30.0;
            for(pose=48;pose<=51;pose++){
                for(int r=0;r<4;r++){
                    rangeX=r==0?64.0:(r==1?184.0:(r==2?249.0:280.0));
                    height=r==0?28.0:(r==1?60.0:(r==2?-18.0:20.0));
                    for(int j=0;j<2;j++){
                        easy=j==1;
                        Start(true);
                        for(int k=0;k<40;k++){
                            speedY=k<10?230.0:(k<20?-230.0:(k<30?0.0:120.0));
                            virtualTime+=deltaTime;frameNumber++;
                            TR_PrePostThinkRockView(body);
                            Check(!g_RockMotion[body].locked && g_RockMotion[body].viewMode==0 && g_RockMotion[body].type==pose-48);
                            if(k==9 || k==19 || k==29 || k==39){
                                Dump3(logged);Dump3(eye);
                                if(easy || !speedY)Check(FloatAbs(logged[1])<0.0001);
                                else Check(logged[1]*speedY>0.0);
                            }
                        }
                        float vel[3]={456.0,-331.0,195.0};
                        PassLaunch(body,vel);
                        TR_EndRockWindup(body,virtualTime,"released",true);
                        Check(!g_bQuickFirstRockThrow[body] && !TR_IsTankThrowPending(body));
                    }
                }
                Start(false);
                int prev=vwrites;
                for(int k=0;k<12;k++){
                    virtualTime+=deltaTime;frameNumber++;
                    eye[1]=float(k*20-110);eye[0]=float(17-k);
                    TR_PrePostThinkRockView(body);
                    Check(eye[1]==float(k*20-110) && eye[0]==float(17-k) && prev==vwrites && !g_RockMotion[body].locked);
                }
                float nativeV[3]={-362.0,654.0,114.0};
                PassLaunch(body,nativeV);
                pose+=20;TR_PrePostThinkRockView(body);pose-=20;
                Check(!TR_IsTankThrowPending(body) && !g_bQuickFirstRockThrow[body]);
                Start(true);stagger=true;TR_PrePostThinkRockView(body);stagger=false;
                Check(!TR_IsTankThrowPending(body) && !g_bQuickFirstRockThrow[body]);
                Start(true);virtualTime+=3.26;TR_PrePostThinkRockView(body);
                Check(!TR_IsTankThrowPending(body) && !g_bQuickFirstRockThrow[body]);
            }
        }
    }
    for(int i=0;i<sizeof(samples);i++){
        float v[3]; v=samples[i];PassLaunch(body,v);
    }
    ai=false;
    float other[3]={123.0,24.0,75.0};
    PassLaunch(body,other);
    print(fail==0?"PASS ":"FAILED ");printnum(total);
    return fail;
}
