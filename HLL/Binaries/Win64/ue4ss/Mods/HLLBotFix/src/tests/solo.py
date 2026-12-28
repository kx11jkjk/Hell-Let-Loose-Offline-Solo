from pathlib import Path
from lupa.lua54 import LuaRuntime
l=LuaRuntime()
s=(Path(__file__).resolve().parents[3]/"HLLoffline_start/Scripts/main.lua").read_text(encoding="utf8")
l.compile(s)
print("PASS: full Lua 5.4 script syntax")
def part(start, end):
 a=s.index(start)
 return s[a:s.index(end,a)]
helpers=part('local function once(q,k,s)','local function enum(')+part('local function v3(x,y,z)','local function step(a,x,y,h)')
pose=part('local function refreshBotMesh','local function equip(b,bot')+part('local Gait=(function()', '-- Ultra-low-CPU lifecycle')
l.execute("""
local function note(text) print(text) end
local function FName(n,flag) return n end
"""+helpers+"""
local function ref(b,path) return b.animClip end
"""+pose+"""
local function make(n,fields)
    local a=fields or {}
    a.IsValid=function()return true end
    a.IsA=function()return true end
    a.GetFullName=function() return n end
    a.GetFName=function()return {ToString=function()return n end}end
    return a
end
local inv=make('weapon')
local a=make('anim',{IsCharacterTargeting=true})
local m=make('mesh',{AnimClass=make('class'),SkeletalMesh=make('soldier')})
local move=make('movement',{MovementMode=1,Velocity=v3(0,0,0)})
local p=make('pawn',{CurrentWeapon=inv,Mesh=m,ads=true})
local bot={alive=true,pawn=p,weapon=inv,tag='Test',pos=v3(0,0,0),num=1,life=1}
local b={slots={bot},nativeFix=true,here=v3(0,0,0)}
inv.MyPawn=p
local set=make('set',{PoseAdsStand=make('stand'),PoseAdsCrouch=make('crouch'),PoseAdsProne=make('prone')})
a.AnimSet=set
function inv:GetTPPAnimationSet() return set end
function inv:IsReloading() return self.reload or false end
function p:IsTargeting() return self.ads end
function p:GetHealthState() return 2 end
function p:GetMovementComponent() return move end
function p:IsSeated() return false end
function p:K2_GetActorRotation() return {Yaw=0} end
function m:GetAnimInstance() return a end
function m:IsComponentTickEnabled() return self.enabled end
function m:SetComponentTickEnabled(value) self.enabled=value end
function m:SetComponentTickInterval(value) self.interval=value end
function m:SetAnimationMode(value) self.resets=(self.resets or 0)+1 end
function m:DoesSocketExist() return true end
function m:GetSocketLocation(n)
    if n=='hand_r' then return v3(0,0,self.hand or 90) end
    if n=='head' then return v3(0,0,160) end
    if n=='foot_l' then return v3(self.stride or 0,0,0) end
    return v3(0,0,0)
end
function a:GetCurrentActiveMontage() return self.active end
function a:Montage_IsPlaying(t) return self.active==t end
function a:PlaySlotAnimationAsDynamicMontage(pose)
    assert(not self.active)
    self.active=make('overlay');self.pose=pose;return self.active
end
function a:Montage_Stop(dt,t) assert(self.active==t and t:GetFullName()=='overlay');self.active=nil end
function p:GetCharacterStance()return 0 end
function p:IsFiring()return false end
b.animClip=make("sprint")
m.bPauseAnims=true;m.bNoSkeletonUpdate=true;m.bOnlyAllowAutonomousTickPose=true
m.VisibilityBasedAnimTickOption=3;m.GlobalAnimRateScale=0
move.Velocity.X=450;b.here=bot.pos;p.ads=false;bot.due=100
for i=1,7 do verifyBotLocomotionAnim(b,bot,10+i*.105) end
assert(bot.gait and m.VisibilityBasedAnimTickOption==0 and m.enabled and not m.bPauseAnims and not m.bNoSkeletonUpdate)
Gait.tick(b,11);assert(a.active and bot.gait.run and not b.gaitError)
inv.reload=true;Gait.tick(b,11.3);assert(not bot.gait and not a.active)
inv.reload=false
for i=1,10 do m.stride=25*math.sin(i);verifyBotLocomotionAnim(b,bot,12+i*.105) end
assert(not bot.gait)
local native=make("reload");a.active=native
for i=1,9 do verifyBotLocomotionAnim(b,bot,20+i*.105) end
assert(not bot.gait and a.active==native)
print("PASS: frozen gait, handoff on reload, regular stride, no override of active montage")
""")
