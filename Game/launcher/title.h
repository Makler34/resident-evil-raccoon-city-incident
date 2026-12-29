// TITLEU.DAT, SLUS-00923. This screen is also the parent of the running
// game. Menu coordinates refer to the central 320 x 240 framebuffer.
static constexpr int leftEdge=(W-960)/2;
static void back(){
    classic::bank.load(home/L"data");
    base=std::make_unique<Bitmap>(W,H,PixelFormat32bppRGB);
    Graphics g(base.get());
    g.Clear(Color(0,0,0));
    classic::Painter p(g,leftEdge);
    p.image(30,0,0);
}
static int count(){return page==0?4:page==1?3:page==2?(int)slots.size()+1:1;}
static int first(){return (page==2)?std::min(std::max(0,selected-3),std::max(0,(int)slots.size()-6)):0;}
static Rect cell(int n){
    if(page==0){
        constexpr int x[]={35,100,165,240},w[]={64,64,74,50};
        return Rect(leftEdge+x[n]*3,192*3,w[n]*3,54);
    }
    if(page==1)return Rect(leftEdge+3*(23+n*94),3*192,3*90,54);
    if(page==2&&n<(int)slots.size())return Rect(leftEdge+3*24,3*(49+(n-first())*25),3*272,3*24);
    return Rect(leftEdge+3*25,3*201,3*74,3*16);
}
static void centred(Graphics&g,const wstring&text,int x,int y,int width,int size,Color color,int style=0){
    Font f(L"Georgia",float(size),style,UnitPixel);
    SolidBrush fill(color);
    StringFormat fmt(StringFormat::GenericTypographic());
    fmt.SetAlignment(StringAlignmentCenter);
    fmt.SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
    g.DrawString(text.c_str(),-1,&f,RectF(float(x),float(y),float(width),size*1.35f),&fmt,&fill);
}
static void draw(){
    Graphics g(frame.get());
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.DrawImage(base.get(),0,0,W,H);
    classic::Painter p(g,leftEdge);
    const Color light(255,230,228,228),grey(255,134,131,140);
    if(page==0){
        // Original text at 1:1. Exit is a fourth choice on Windows.
        constexpr int u[]={0,64,0,164},v[]={104,104,128,72},w[]={48,50,59,41};
        for(int i=0;i<4;i++){
            int x=(cell(i).X-leftEdge+cell(i).Width/2)/3-w[i]/2;
            p.image(31,x,194,u[i],v[i],w[i],12);
            if(i!=selected)p.block(x,194,w[i],12,0x81000000);
        }
        p.image(31,59,213,0,160,103,8);
        p.image(31,59,221,0,168,207,8);
    }else if(page==1){
        const wchar_t* labels[]={L"A + B",L"B + A",L"Назад"};
        for(int n=0;n<3;n++){
            auto r=cell(n);
            centred(g,labels[n],r.X,r.Y+6,r.Width,31,n==selected?light:grey,FontStyleBold);
        }
        const wchar_t* branch[]={L"Леон A    /    Клэр B",L"Клэр A    /    Леон B",L"Главное меню"};
        centred(g,branch[selected],leftEdge,628,960,23,light);
        centred(g,L"Джилл    ·    RE3 Hard    /    RE2 Normal",leftEdge,672,960,18,grey);
    }else{
        p.block(0,0,320,240,0xd2000000);
        p.panel(16,16,288,208);
        if(page==2){
            p.image(31,135,27,64,104,50,12);
            if(slots.empty()){
                centred(g,L"Сохранений пока нет",leftEdge,284,960,31,light);
                centred(g,L"Для записи найдите печатную машинку и чернильную ленту.",leftEdge,345,960,21,grey);
            }
            int start=first(),stop=std::min(start+6,(int)slots.size());
            for(int j=start;j<stop;++j){
                Slot s=slots[j];auto r=cell(j);
                if(j==selected)rect(g,r.X,r.Y,r.Width,r.Height,Color(106,25,24));
                auto c=s.valid?(j==selected?light:Color(179,176,183)):accent;
                txt(g,(s.story?L"B+A   ":L"A+B   ")+num2(s.n),r.X+15.f,r.Y+18.f,22,c,FontStyleBold,L"Georgia");
                txt(g,s.valid?place(s.room):L"Запись повреждена",r.X+153.f,r.Y+9.f,22,c,FontStyleRegular,L"Georgia");
                if(s.valid)txt(g,L"Джилл    /    "+num2(s.ticks/108000)+L":"+num2(s.ticks/1800%60)+L"    /    Ленты  "+std::to_wstring(s.ribbons),r.X+154.f,r.Y+41.f,16,c);
                txt(g,stamp(s.time),r.X+510.f,r.Y+24.f,17,dim,0,L"Segoe UI",284);
            }
            if(slots.size()>6)txt(g,std::to_wstring(start+1)+L" – "+std::to_wstring(stop)+L"   /   "+std::to_wstring(slots.size()),leftEdge+585.f,610.f,18,grey,0,L"Segoe UI",285);
        }else{
            p.image(31,130,27,0,128,59,12);
            const wchar_t* keys[]={L"W  S  A  D",L"Shift",L"F",L"E",L"Q  +  E",L"R",L"Tab",L"Q  /  F",L"M  /  J",L"Enter",L"Esc",L"F11"};
            const wchar_t* pads[]={L"Крестовина",L"X",L"Левый стик",L"A",L"LT  +  RT",L"LB",L"Y",L"RB  /  левый стик",L"Back  /  правый стик",L"A",L"B",L"—"};
            const wchar_t* names[]={L"Движение и поворот",L"Бег",L"Разворот на 180°",L"Действие · подняться · спуститься",L"Прицел и выстрел",L"Перезарядка · объединение",L"Инвентарь · смена отсека",L"Разделы · команды предмета",L"Карта · документы в инвентаре",L"Подтвердить · масштаб карты",L"Назад · пауза",L"Полный экран"};
            for(int i=0;i<12;i++){
                float y=143+i*37.f;
                txt(g,keys[i],leftEdge+93.f,y,20,light,FontStyleBold);
                txt(g,pads[i],leftEdge+249.f,y,20,dim);
                txt(g,names[i],leftEdge+512.f,y,20,light);
            }
        }
        auto r=cell(count()-1);
        if(selected==count()-1)rect(g,r.X,r.Y,r.Width,r.Height,Color(106,25,24));
        centred(g,L"Назад",r.X,r.Y+9,r.Width,22,light);
    }
    if(!errorLine.empty()){
        p.block(0,210,320,30,0xf0000000);
        centred(g,errorLine,leftEdge,648,960,19,accent);
    }
}
