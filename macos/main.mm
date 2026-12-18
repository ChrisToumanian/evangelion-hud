#include "engine.hpp"
#import <Cocoa/Cocoa.h>
#import <QuartzCore/QuartzCore.h>
#include <curl/curl.h>
#import <ServiceManagement/ServiceManagement.h>
#include <cassert>

namespace hud {int previews();}
CGImageRef snapshot(hud::Engine::Image,bool);

static NSString* label(const std::wstring& text){
    return [NSString stringWithUTF8String:mac::utf8(text).c_str()]?:@"";
}
static NSMenu* submenu(NSMenu* parent,NSString* title){
    NSMenuItem* item=[parent addItemWithTitle:title action:nil keyEquivalent:@""];
    item.submenu=[[NSMenu alloc] initWithTitle:title];
    return item.submenu;
}

// The menu bar is the only interactive part of the widget. An ordinary
// desktop click or trackpad gesture always goes straight to the Finder.
@interface HUDWindow : NSWindow
@end
@implementation HUDWindow
- (BOOL)canBecomeKeyWindow {return !self.ignoresMouseEvents;}
@end

@interface Controller : NSObject <NSApplicationDelegate,NSMenuDelegate>
@end
@implementation Controller {
    NSStatusItem* status;
    HUDWindow* window;
    CALayer* canvas;
    int testStage;
    dispatch_queue_t renderer;
    std::unique_ptr<hud::Engine> engine;
    hud::Config config;
    NSTimer* timer;
    NSPoint origin;
    id monitor;
    BOOL saver,hidden,busy,dirty,held,shuffle,searching;
    int reveal;
    NSUInteger revision;
    NSRect display;
    CGFloat density;
}
- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    if([NSProcessInfo.processInfo.arguments containsObject:@"--smoke"]){
        // Exercise the real menu, window and saver without any external feeds.
        testStage=1;
        fprintf(stderr,"Starting with default readings and offline feeds.\n");
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,20*NSEC_PER_SEC),dispatch_get_main_queue(),^{
            if(testStage)abort();
        });
    }else hud::loadConfig(hud::settingsPath(false),config);
    status=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength];
    status.button.title=@"N@";
    status.button.toolTip=@"NORAD@home";
    status.menu=[NSMenu new];status.menu.delegate=self;
    renderer=dispatch_queue_create("net.zipfx.norad.render",DISPATCH_QUEUE_SERIAL);
    engine=std::make_unique<hud::Engine>();
    reveal=hud::Count;
    window=[[HUDWindow alloc] initWithContentRect:NSMakeRect(0,0,1,1)
             styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    window.releasedWhenClosed=NO;
    window.hasShadow=NO;
    window.contentView.wantsLayer=YES;
    // Own a sublayer so AppKit can redraw its backing layer at any time.
    canvas=[CALayer layer];
    canvas.contentsGravity=kCAGravityResize;
    [window.contentView.layer addSublayer:canvas];
    [self configure];
    __weak Controller* app=self;
    monitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown|NSEventMaskLeftMouseDown|
            NSEventMaskRightMouseDown|NSEventMaskOtherMouseDown|NSEventMaskScrollWheel handler:^NSEvent*(NSEvent* event){
        Controller* target=app;
        if(target && target->saver){[target leaveSaver];return nil;}
        return event;
    }];
    [self tick];
}
- (NSScreen*)screen {
    for(NSScreen* screen in NSScreen.screens)
        if(config.monitor==mac::wide(screen.localizedName.UTF8String))return screen;
    return NSScreen.screens.firstObject;
}
- (void)configure {
    ++revision;
    dirty=YES;
    NSScreen* screen=[self screen];
    display=saver?screen.frame:screen.visibleFrame;
    density=screen.backingScaleFactor;
    window.opaque=saver;
    window.backgroundColor=saver?NSColor.blackColor:NSColor.clearColor;
    window.ignoresMouseEvents=!saver;
    window.level=saver?NSScreenSaverWindowLevel:CGWindowLevelForKey(kCGDesktopWindowLevelKey)+1;
    window.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorStationary|
                              NSWindowCollectionBehaviorIgnoresCycle|NSWindowCollectionBehaviorFullScreenAuxiliary;
    canvas.contentsScale=density;
    window.alphaValue=saver?1:config.brightness/100.;
    [timer invalidate];
    if(hidden && !saver)return;
    // Idle layouts only wake once a second. Faster ticks never trigger new network requests.
    BOOL moving=saver || config.fullMap || (config.animate && config.theme());
    timer=[NSTimer timerWithTimeInterval:moving?.04:1 target:self selector:@selector(tickTimer:) userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
}
- (void)startSaver {
    saver=YES;origin=NSEvent.mouseLocation;
    [self configure];
    canvas.contents=nil;
    [window setFrame:display display:YES];
    [NSApp activateIgnoringOtherApps:YES];
    [window makeKeyAndOrderFront:nil];
    [NSCursor hide];
    [self tick];
}
- (void)leaveSaver {
    if(!saver)return;
    [NSCursor unhide];
    [window orderOut:nil];
    saver=NO;
    [self configure];
    [self tick];
}
- (void)applicationDidResignActive:(NSNotification*)note {if(saver)[self leaveSaver];}
- (void)applicationDidChangeScreenParameters:(NSNotification*)note {
    if(window){[self leaveSaver];[self configure];}
}
- (void)applicationWillTerminate:(NSNotification*)note {
    if(saver)[NSCursor unhide];
    [timer invalidate];
    if(monitor)[NSEvent removeMonitor:monitor];
}
// A GUI smoke run must exercise the window server, including an actual
// switch to full screen and back, in addition to the offline PNG tests.
- (void)checkWindow {
    assert(window.isVisible && canvas.contents && !CGRectIsEmpty(canvas.bounds));
    if(testStage==1){
        assert(window.ignoresMouseEvents && !window.opaque);
        [self menuNeedsUpdate:status.menu];
        assert(status.menu.numberOfItems>6);
        testStage=2;
        fprintf(stderr,"Switching on Full size map from the running app.\n");
        [self invoke:[status.menu itemWithTitle:@"Full size map"]];
        assert(config.fullMap);
    }else if(testStage==2){
        assert(engine->wall && engine->wall->widget && engine->wall->survey.mapWidth>0);
        fprintf(stderr,"Received widget map. Waiting for a refreshed frame.\n");
        testStage=3;
    }else if(testStage==3){
        testStage=4;
        [self startSaver];
    }else if(testStage==4){
        assert(!window.ignoresMouseEvents && window.opaque && NSEqualRects(window.frame,display));
        assert(config.fullMap && engine->wall && !engine->wall->widget);
        fprintf(stderr,"Received screen saver map.\n");
        testStage=5;
        [self leaveSaver];
    }else if(testStage==5){
        assert(engine->wall && engine->wall->widget);
        testStage=6;
        config.fullMap=false;
        [self save];
    }else{
        assert(window.ignoresMouseEvents && !saver);
        testStage=0;
        fprintf(stderr,"Passed AppKit menu, full size widget map, screen saver map and return to desktop.\n");
        [NSApp terminate:nil];
    }
}
- (void)tickTimer:(NSTimer*)sender {[self tick];}
- (void)tick {
    if(saver){
        NSPoint mouse=NSEvent.mouseLocation;
        if(hypot(mouse.x-origin.x,mouse.y-origin.y)>3){[self leaveSaver];return;}
    }
    if(busy || (!saver && hidden) || display.size.width<64 || display.size.height<64)return;
    busy=YES;
    const auto serial=revision;
    const bool full=saver,changed=dirty,hold=held,randomize=shuffle;
    const int requested=reveal;
    reveal=hud::Count;
    dirty=shuffle=NO;
    const int w=int(display.size.width*density),h=int(display.size.height*density);
    auto active=config.active();
    for(int i=0;i<hud::ReadingEnd;++i)if(!hud::macSupported(hud::Metric(i)))active.setReading(hud::Metric(i),false);
    const auto grid=full?hud::SaverFrame::gridFor(w,h):
        hud::fitGrid({L"",{0,0,w,h},unsigned(density*96),true},active);
    dispatch_async(renderer,^{
        @autoreleasepool {
            auto& model=engine->model;
            if(changed)model.layout.settle(GetTickCount64());
            model.layout.held=hold;
            if(requested!=hud::Count){
                auto metric=hud::Metric(requested);
                if(hud::extra(metric))engine->board.show(model,metric,GetTickCount64());
                else model.layout.reveal(metric,GetTickCount64());
            }
            if(randomize)model.shuffleOnce(active);
            auto frame=engine->draw(active,grid,full,w,h,changed);
            auto image=snapshot(frame,full);
            dispatch_async(dispatch_get_main_queue(),^{
                busy=NO;
                if(image && serial==revision && (!hidden||saver)){
                    NSRect rect=display;
                    if(!full){
                        CGFloat width=frame.w/density,height=frame.h/density;
                        CGFloat dx=std::max<CGFloat>(0,display.size.width-width);
                        CGFloat dy=std::max<CGFloat>(0,display.size.height-height);
                        CGFloat mx=std::min<CGFloat>(dx/2,config.margin),my=std::min<CGFloat>(dy/2,config.margin);
                        rect=NSMakeRect(display.origin.x+((config.corner&1)?dx-mx:mx),
                                        display.origin.y+((config.corner&2)?my:dy-my),width,height);
                    }
                    if(!NSEqualRects(rect,window.frame))[window setFrame:rect display:NO];
                    [CATransaction begin];[CATransaction setDisableActions:YES];
                    canvas.frame=window.contentView.bounds;
                    canvas.contents=(__bridge id)image;
                    [CATransaction commit];
                    if(!window.visible)[window orderFrontRegardless];
                    if(testStage)[self checkWindow];
                }
                if(image)CGImageRelease(image);
                if(dirty && (!hidden||saver))[self tick];
            });
        }
    });
}
- (void)save {
    if(!hud::saveConfig(hud::settingsPath(false),config)){
        NSAlert* alert=[NSAlert new];alert.messageText=@"Couldn’t save NORAD@home settings.";
        alert.informativeText=@"Your changes will last until you quit the app.";[alert runModal];
    }
    [self configure];[self tick];
}
- (void)colorChanged:(NSColorPanel*)panel {
    auto rgb=[panel.color colorUsingColorSpace:NSColorSpace.sRGBColorSpace];
    config.color=RGB(lround(rgb.redComponent*255),lround(rgb.greenComponent*255),lround(rgb.blueComponent*255));
    [self save];
}
- (void)powerRate {
    [NSApp activateIgnoringOtherApps:YES];
    NSAlert* dialog=[NSAlert new];
    dialog.messageText=@"Electricity cost per kWh in USD";
    dialog.informativeText=@"Uses CPU and GPU readings from power.csv. Enter zero to disable the estimate.";
    NSTextField* value=[[NSTextField alloc] initWithFrame:NSMakeRect(0,0,220,24)];
    NSNumberFormatter* format=[NSNumberFormatter new];
    format.numberStyle=NSNumberFormatterDecimalStyle;
    format.minimum=@0;format.maximum=@1000;
    format.maximumFractionDigits=6;
    value.formatter=format;
    value.doubleValue=config.energyRate;
    dialog.accessoryView=value;
    [dialog addButtonWithTitle:@"Save"];[dialog addButtonWithTitle:@"Cancel"];
    if([dialog runModal]!=NSAlertFirstButtonReturn)return;
    NSNumber* rate=[format numberFromString:value.stringValue];
    if(rate && rate.doubleValue>=0 && rate.doubleValue<=1000){
        config.energyRate=rate.doubleValue;
        [self save];
    }
}
- (void)location {
    [NSApp activateIgnoringOtherApps:YES];
    NSAlert* dialog=[NSAlert new];
    dialog.messageText=@"Find a city";
    dialog.informativeText=@"Weather, maps and nearby readings use this location.";
    NSTextField* query=[[NSTextField alloc] initWithFrame:NSMakeRect(0,0,285,24)];
    query.stringValue=label(config.place.name);
    dialog.accessoryView=query;
    [dialog addButtonWithTitle:@"Search"];[dialog addButtonWithTitle:@"Cancel"];
    dialog.window.initialFirstResponder=query;
    if([dialog runModal]!=NSAlertFirstButtonReturn || !query.stringValue.length)return;
    searching=YES;
    auto name=mac::wide(query.stringValue.UTF8String);
    auto language=config.language;
    dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED,0),^{
        auto result=hud::searchPlaces(name,language);
        dispatch_async(dispatch_get_main_queue(),^{
            searching=NO;
            if(saver)[self leaveSaver];
            [NSApp activateIgnoringOtherApps:YES];
            NSAlert* alert=[NSAlert new];
            if(result.matches.empty()){
                alert.messageText=@"No matches found";
                alert.informativeText=label(result.error);
                [alert runModal];return;
            }
            alert.messageText=@"Choose a location";
            NSPopUpButton* list=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(0,0,340,26)];
            for(auto& place:result.matches)[list.menu addItemWithTitle:label(place.name+L" · "+place.region) action:nil keyEquivalent:@""];
            [list selectItemAtIndex:0];alert.accessoryView=list;
            [alert addButtonWithTitle:@"Use location"];[alert addButtonWithTitle:@"Cancel"];
            if([alert runModal]==NSAlertFirstButtonReturn && list.indexOfSelectedItem>=0){
                config.place=result.matches[list.indexOfSelectedItem];[self save];
            }
        });
    });
}
- (void)invoke:(NSMenuItem*)sender {
    void (^handler)(void)=sender.representedObject;
    handler();
}
- (void)menuNeedsUpdate:(NSMenu*)root {
    [root removeAllItems];
    auto item=[&](NSMenu* menu,NSString* title,bool on,void (^handler)(void)){
        NSMenuItem* entry=[menu addItemWithTitle:title action:@selector(invoke:) keyEquivalent:@""];
        entry.target=self;
        entry.representedObject=[handler copy];
        entry.state=on?NSControlStateValueOn:NSControlStateValueOff;
        return entry;
    };
    auto toggle=[&](NSMenu* menu,const wchar_t* name,bool hud::Config::*key){
        item(menu,label(config.tr(name)),config.*key,^{config.*key=!(config.*key);[self save];});
    };
    auto choices=[&](NSMenu* menu,NSString* title,int hud::Config::*key,auto&& values,NSString* suffix){
        auto sub=submenu(menu,title);
        for(int number:values)item(sub,[NSString stringWithFormat:@"%d%@",number,suffix],config.*key==number,
            ^{config.*key=number;[self save];});
    };
    item(root,@"Start screen saver",false,^{[self startSaver];});
    item(root,hidden?@"Show widget":@"Hide widget",false,^{
        hidden=!hidden;
        if(hidden)[window orderOut:nil];
        [self configure];[self tick];
    });
    item(root,@"Hold layout",held,^{held=!held;dirty=YES;[self tick];});
    item(root,@"Shuffle now",false,^{shuffle=dirty=YES;[self tick];});
    [root addItem:NSMenuItem.separatorItem];
    auto mode=submenu(root,label(config.tr(L"Operating mode")));
    for(int i=0;i<hud::ModeCount;++i)
        item(mode,label(config.tr(hud::modes[i])),config.mode==i,^{config.selectMode(hud::Mode(i));[self save];});
    auto readings=submenu(root,label(config.tr(L"Readings")));
    auto pinned=submenu(readings,@"Lock readings");
    item(readings,@"Enable all",false,^{config.setAllReadings(true);[self save];});
    item(readings,@"Clear all",false,^{config.setAllReadings(false);[self save];});
    [readings addItem:NSMenuItem.separatorItem];
    for(int i=1;i<hud::ModeCount;++i){
        auto group=submenu(readings,label(config.tr(hud::modes[i])));
        for(int j=0;j<hud::ReadingEnd;++j){
            auto metric=hud::Metric(j);
            if(metric==hud::Count || metric==hud::EndMetric)continue;
            int category=metric==hud::LaunchBar?hud::SpaceMode:hud::SystemMode;
            if(metric>hud::EndMetric?category!=i:!hud::inMode(hud::Mode(i),metric))continue;
            auto entry=item(group,label(config.tr(hud::readingName(metric))),config.readingOn(metric),^{
                bool on=!config.readingOn(metric);
                config.setReading(metric,on);
                if(on && metric<hud::EndMetric)reveal=metric;
                [self save];
            });
            if(hud::macSupported(metric) && config.readingOn(metric)){
                item(pinned,entry.title,config.locks[metric],^{
                    auto fit=hud::fitGrid({L"",{0,0,int(display.size.width),int(display.size.height)},96,true},config);
                    if(config.toggleLock(metric,fit.capacity(),fit.columns*fit.lanes())){
                        if(config.locks[metric] && metric<hud::EndMetric)reveal=metric;
                        [self save];
                    }else NSBeep();
                });
            }
            switch(metric){
                case hud::GpuWatts:case hud::CpuWatts:case hud::Vram:case hud::Health:case hud::LocalAI:
                case hud::PcPower:case hud::EnergyUse:case hud::PowerCost:
                    entry.title=[entry.title stringByAppendingString:@" (CSV)"];
                    break;
                default:break;
            }
            if(!hud::macSupported(metric)){
                entry.title=[entry.title stringByAppendingString:@" (unavailable)"];
                entry.state=NSControlStateValueOff;entry.action=nil;
            }
        }
    }
    auto skins=submenu(root,label(config.tr(L"Skin")));
    for(size_t i=0;i<hud::skins().size();++i){
        item(skins,label(hud::skins()[i].name),config.skin==i,^{
            config.skin=i;config.color=config.skinPrimary();[self save];
        });
    }
    toggle(root,L"Full size map",&hud::Config::fullMap);
    NSMenu* options=submenu(root,label(config.tr(L"Settings")));
    auto login=SMAppService.mainAppService;
    BOOL enabled=login.status==SMAppServiceStatusEnabled || login.status==SMAppServiceStatusRequiresApproval;
    item(options,@"Open at login",enabled,^{
        NSError* error=nil;
        BOOL ok=enabled?[login unregisterAndReturnError:&error]:[login registerAndReturnError:&error];
        if(!ok && error)[[NSAlert alertWithError:error] runModal];
        else if(login.status==SMAppServiceStatusRequiresApproval)[SMAppService openSystemSettingsLoginItems];
    });
    auto city=item(options,searching?@"Searching…":[@"Location · " stringByAppendingString:label(config.place.name)],false,^{[self location];});
    if(searching)city.action=nil;
    auto appearance=submenu(options,label(config.tr(L"Appearance")));
    item(appearance,@"Primary color…",false,^{
        NSColorPanel* panel=NSColorPanel.sharedColorPanel;
        panel.color=[NSColor colorWithSRGBRed:GetRValue(config.color)/255. green:GetGValue(config.color)/255.
                              blue:GetBValue(config.color)/255. alpha:1];
        [panel setTarget:self];[panel setAction:@selector(colorChanged:)];
        [NSApp activateIgnoringOtherApps:YES];[panel orderFront:nil];
    });
    auto corners=submenu(appearance,@"Corner");
    for(int i=0;i<4;i++)item(corners,label(config.tr(hud::corners[i])),config.corner==i,^{config.corner=i;[self save];});
    auto displayMenu=submenu(appearance,@"Display");
    item(displayMenu,@"Primary",config.monitor.empty(),^{config.monitor.clear();[self save];});
    for(NSScreen* screen in NSScreen.screens){
        auto name=mac::wide(screen.localizedName.UTF8String);
        item(displayMenu,screen.localizedName,config.monitor==name,^{config.monitor=name;[self save];});
    }
    constexpr int sizes[]={1,2,3,4,5,6,7,8,9,10},brightness[]={20,40,60,80,100},limits[]={1,2,4,6,8,10,12,16,24,32,48,64};
    choices(appearance,@"Brightness",&hud::Config::brightness,brightness,@"%");
    choices(appearance,@"Scale",&hud::Config::scale,hud::scales,@"%");
    choices(appearance,@"Columns",&hud::Config::columns,sizes,@"");
    choices(appearance,@"Rows",&hud::Config::rows,sizes,@"");
    choices(options,@"Switching pace",&hud::Config::switchSeconds,hud::switchIntervals,@" s");
    choices(options,@"Highlights per category",&hud::Config::mapHighlights,limits,@"");
    choices(options,@"Launch radius",&hud::Config::launchRadius,hud::launchRadii,@" mi");
    item(options,@"Electricity rate…",false,^{[self powerRate];});
    auto languages=submenu(options,@"Language");
    for(size_t i=0;i<std::size(hud::locales);++i)
        item(languages,label(hud::locales[i].name),size_t(config.language)==i,^{config.language=hud::Language(i);[self save];});
    toggle(options,L"Shuffle sections",&hud::Config::shuffle);
    toggle(options,L"Animations",&hud::Config::animate);
    toggle(options,L"Sound effects",&hud::Config::tones);
    toggle(options,L"Decorative Japanese",&hud::Config::decorativeJapanese);
    toggle(options,L"Use UTC",&hud::Config::useUtc);
    toggle(options,L"Fahrenheit",&hud::Config::fahrenheit);
    toggle(options,L"Show public IP",&hud::Config::publicIp);
    toggle(options,L"Government aircraft only",&hud::Config::governmentAircraftOnly);
    toggle(options,L"Hide stationary vessels",&hud::Config::hideStationary);
    toggle(options,L"Air traffic map",&hud::Config::aircraftMap);
    toggle(options,L"Marine traffic map",&hud::Config::marineMap);
    toggle(options,L"Satellite map",&hud::Config::satelliteMap);
    toggle(options,L"Prioritize alerts",&hud::Config::priority);
    toggle(options,L"Hide Starlink",&hud::Config::hideStarlink);
    toggle(options,L"Hide NORAD satellites",&hud::Config::hideNorad);
    toggle(options,L"SpaceX only",&hud::Config::spaceXOnly);
    [root addItem:NSMenuItem.separatorItem];
    item(root,@"Quit NORAD@home",false,^{[NSApp terminate:nil];}).keyEquivalent=@"q";
}
@end

int main(int argc,char** argv){
    @autoreleasepool {
        setlocale(LC_CTYPE,"en_US.UTF-8");
        curl_global_init(CURL_GLOBAL_DEFAULT);
        if(argc==2 && std::string_view(argv[1])=="--test")return hud::previews();
        if(argc==2 && std::string_view(argv[1])=="--check-weather"){
            auto result=hud::forecast(hud::Config{}.place);
            fprintf(stderr,"Tokyo weather returned %zu forecast days.\n",result.weather.days.size());
            return result.weather.days.size()==7?0:1;
        }
        NSApplication* app=NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
        Controller* controller=[Controller new];
        app.delegate=controller;
        [app run];
    }
    return 0;
}
