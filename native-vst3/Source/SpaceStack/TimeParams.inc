 const std::string timing="Free|1/32|1/16|1/16 dotted|1/16 triplet|1/8|1/8 dotted|1/8 triplet|1/4|1/4 dotted|1/4 triplet|1/2|Whole";
 if(k==9){v("Left ms",1,3000,250);v("Right ms",1,3000,375);m("Left sync",timing,5);m("Right sync",timing,6);v("Feedback",0,94,36);on("Ping pong");hz("Legacy HP",20);hz("Legacy LP",20000);v("Width",0,180,100);v("Mix",0,100,25);v("Saturation",0,100,0);v("Bass dB",-15,15,0);v("Mid dB",-15,15,0);v("Treble dB",-15,15,0);}
 if(k==10){m("Space","Hall|Plate|Modulated Hall");v("Pre ms",0,300,15);v("Decay s",.15,15,2.8);v("Size",0,100,55);v("Diffusion",0,100,75);hz("Damping",6500);v("Mod depth",0,100,18);v("Rate Hz",.05,3,.32);v("Width",0,180,110);v("Early",0,100,35);hz("Legacy HP",20);hz("Legacy LP",20000);v("Mix",0,100,24);v("Bass dB",-15,15,0);v("Mid dB",-15,15,0);v("Treble dB",-15,15,0);}
 if(k==9||k==10){v("Bass edge",40,900,220);v("Treble edge",1000,16000,3200);hz("Wet low cut",20);hz("Wet high cut",20000);for(auto name:{"Wet low Hz","Wet mid Hz","Wet high Hz"})v(name,0,20000,0);}
 if(k==9){m("Character","Classic|Diffuse");v("Ducking",0,100,0);v("Feedback diffusion",0,100,35);}
 if(k==10)v("Ducking",0,100,0);
 if(k==11||k==12){
  bool jet=k==12;
  v("Rate Hz",.02,10,jet?.17:.23);v("Depth",0,100,jet?78:65);
  if(jet)v("Delay ms",.1,14,.9);else hz("Centre Hz",800);
  v("Feedback",-90,90,jet?72:30);v("Mix",0,100,50);v("Stereo deg",0,180,jet?28:90);
  m("Wave","Sine|Triangle");m("Sync",timing+"|2 bars|4 bars|8 bars"+(jet?"":"|16 bars|32 bars"),jet?14:0);
 }
 if(k==13){m("Colour","Body|Punch|Air|Glue");v("Amount",0,100,35);}
 if(k==14){m("Pattern","Pulse|Offbeat|Quarter|Lift|Pairs|Long|Skip|Syncopate|Reverse step|Lift end|Gallop|Hold|Bounce|Broken|Drive|Push|Swell|Rise|Pluck|Pump|Custom");
 m("Length","1/4 bar|1/2 bar|1 bar|2 bars|4 bars",2);m("Timing","Straight|Dotted|Triplet");v("Curve",0,100,15);v("Depth",0,100,100);v("Smooth ms",.2,80,3);hz("Bass protect",20);v("Mix",0,100,100);
 for(int i=0;i<64;i++)v("Point "+std::to_string(i+1),0,100,i%8<4?100:0);}
