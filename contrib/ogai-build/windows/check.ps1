# l.ps1 : all seven types through the one API on Windows, each answer checked.
$ErrorActionPreference='Continue'; $ProgressPreference='SilentlyContinue'; $h='http://10.0.2.2:8770'
$d="$env:USERPROFILE\ogai-one"; Set-Location $d; $api='http://127.0.0.1:13525/api/v1'; $script:o=''
Get-Process lemond,llama-server,sd-server,whisper-server -ErrorAction SilentlyContinue | Stop-Process -Force
foreach($f in 'sdturbo.gguf','wanvae.safetensors','lingbot.gguf','qwen3vl4b.gguf','boat.json'){ if(!(Test-Path $f)){ curl.exe -s -o $f "$h/$f" } }
Remove-Item -Recurse -Force lem -ErrorAction SilentlyContinue; curl.exe -s -o lem.zip "$h/lem.zip"; Expand-Archive -Force lem.zip .; New-Item -ItemType Directory -Force lem\cache | Out-Null
# The engines this API starts, from the same patched sources as Linux and Android.
curl.exe -s -f -o eng.zip "$h/eng.zip"; Remove-Item -Recurse -Force one -ErrorAction SilentlyContinue; Expand-Archive -Force eng.zip one  # only this build's files
$k=[guid]::NewGuid().ToString('N'); $env:LEMONADE_API_KEY=$k; $env:LLAMA_API_KEY=$k; $auth="authorization: Bearer $k"
function send($n){ Invoke-RestMethod -Uri "http://10.0.2.2:8765/log/$n" -Method Post -Body $script:o | Out-Null }
$p=Start-Process -PassThru -WindowStyle Hidden -WorkingDirectory "$d\lem" -FilePath lem\lemond.exe -ArgumentList '--port','13525','--host','127.0.0.1','--no-broadcast',"$d\lem\cache","$d\lem\cfg" -RedirectStandardError lem\err.log -RedirectStandardOutput lem\out.log
curl.exe -s --retry 40 --retry-delay 1 --retry-all-errors -f -H $auth -o NUL "$api/models"
function js($path,$body){ $f="$d\lem\body.json"; [IO.File]::WriteAllText($f,($body|ConvertTo-Json -Depth 9 -Compress)); curl.exe -s -m 280 -H $auth "$api$path" -H 'content-type: application/json' -d "@$f" }
function run($name,$sb){ $t=[Diagnostics.Stopwatch]::StartNew(); try{ $r=& $sb }catch{ $r=@($false,"ERR $_") }; $s="$(if($r[0]){'ok'}else{'FAILED'}) $name $([math]::Round($t.Elapsed.TotalSeconds,1))s $($r[1])"; Write-Host $s; $script:o+="$s`n"; send 'ogai-api' }
function cut($x){ $x="$x"; $x.Substring(0,[math]::Min(300,$x.Length)) }
function ask($c){ $r=js '/chat/completions' @{model='chat';messages=@(@{role='user';content=$c});max_tokens=60;temperature=0;chat_template_kwargs=@{enable_thinking=$false}}; $j=$r|ConvertFrom-Json; if($j.choices){ $j.choices[0].message.content }else{ $r } }
run 'chat' { $a=ask 'What is the capital of France? One word.'; @(($a -match 'Paris'),(cut $a)) }
run 'search' { $v=foreach($t in 'a red bicycle','a crimson bike','tax return form'){ $r=js '/embeddings' @{model='search';input=$t}; ,(($r|ConvertFrom-Json).data[0].embedding) }
 function cos($a,$b){ $s=0.0;$x=0.0;$y=0.0; for($i=0;$i -lt $a.Count;$i++){ $s+=$a[$i]*$b[$i];$x+=$a[$i]*$a[$i];$y+=$b[$i]*$b[$i] }; $s/[math]::Sqrt($x*$y) }
 $p1=cos $v[0] $v[1]; $p2=cos $v[0] $v[2]; @(($p1 -gt $p2+0.2),"$([math]::Round($p1,2)) against $([math]::Round($p2,2))") }
run 'voice' { [IO.File]::WriteAllText("$d\lem\v.json",'{"model":"voice","input":"The harbour was quiet before dawn.","voice":"af_heart","response_format":"wav"}'); curl.exe -s -m 200 -H $auth "$api/audio/speech" -H 'content-type: application/json' -d "@$d\lem\v.json" -o lem\voice.wav; $n=(Get-Item lem\voice.wav).Length; @(($n -gt 60000),"$n bytes $(if($n -lt 2000){Get-Content lem\voice.wav})") }
run 'speech' { $r=curl.exe -s -m 200 -H $auth "$api/audio/transcriptions" -F model=hear -F "file=@$d\lem\voice.wav"; @(("$r" -match 'harbou?r was quiet before dawn'),(cut $r)) }
run 'picture' { $r=js '/images/generations' @{model='picture';prompt='a red bicycle leaning on a blue wall, photo';size='512x512';steps=2;cfg_scale=1;seed=7;response_format='b64_json'}; $j=$r|ConvertFrom-Json; if(!$j.data){ return @($false,(cut $r)) }; $x=[Convert]::FromBase64String($j.data[0].b64_json); [IO.File]::WriteAllBytes("$d\lem\pic.png",$x); @(($x.Length -gt 200000),"$($x.Length) bytes") }
run 'vision' { $i=[Convert]::ToBase64String([IO.File]::ReadAllBytes("$d\lem\pic.png")); $a=ask @(@{type='image_url';image_url=@{url="data:image/png;base64,$i"}},@{type='text';text='What object is this and what colour is the wall? One sentence.'}); @(("$a" -match 'bicycle|bike' -and "$a" -match 'blue'),(cut $a)) }
run 'video' { $r=js '/videos' @{model='video';prompt=[IO.File]::ReadAllText("$d\boat.json");width=480;height=288;video_frames=9;fps=24;steps=8;cfg_scale=3;flow_shift=3;sampling_method='euler';seed=7}; $id=($r|ConvertFrom-Json).id; if(!$id){ return @($false,(cut $r)) }
 $e=(Get-Date).AddSeconds(280); do{ Start-Sleep 2; $s=curl.exe -s -m 20 -H $auth "$api/videos/$id"; $q=($s|ConvertFrom-Json).status }while(($q -notin 'completed','failed','cancelled') -and ((Get-Date) -lt $e))
 if($q -ne 'completed'){ return @($false,(cut $s)) }; curl.exe -s -m 60 -H $auth "$api/videos/$id/content" -o lem\clip.webm; $n=(Get-Item lem\clip.webm).Length; @(($n -gt 5000),"$n bytes") }
# Which chip ran each model still loaded, in the engine's own words. This machine has no graphics card, so it must say cpu.
$hl=(curl.exe -s -m 20 -H $auth "$api/health"|ConvertFrom-Json).all_models_loaded
foreach($x in $hl){ $r=$x.ran_on; $script:o+="$(if($r.type -eq 'cpu'){'ok'}else{'FAILED'}) chip $($x.model_name): $($r.type) $($r.device)`n" }
# No key, no answer: from the API, and from each engine's own port.
$c=curl.exe -s -m 10 -o NUL -w '%{http_code}' "$api/models"; $script:o+="$(if($c -eq '401'){'ok'}else{'FAILED'}) lock api: no key $c`n"
foreach($x in 'chat','search','voice','hear','picture'){ js '/load' @{model_name=$x} | Out-Null
 $u=((curl.exe -s -m 20 -H $auth "$api/health"|ConvertFrom-Json).all_models_loaded | ? { $_.model_name -match "(^|\.)$x`$" } | select -First 1).backend_url
 $port=if("$u" -match ':(\d+)'){$Matches[1]}else{'0'}; $c=foreach($t in '','nope',$k){ curl.exe -s -m 10 -o NUL -w '%{http_code}' -H "authorization: Bearer $t" "http://127.0.0.1:$port/props" }
 $script:o+="$(if($c[0] -eq '401' -and $c[1] -eq '401' -and $c[2] -in '200','404'){'ok'}else{'FAILED'}) lock $x port ${port}: no key $($c[0]), wrong key $($c[1]), right key $($c[2])`n" }
$m=Get-Process llama-server,sd-server,whisper-server -ErrorAction SilentlyContinue | % { $_.Modules } | ? { $_.ModuleName -match '^(lib)?ggml-(base|cpu)' } | % { $_.FileName } | sort -Unique
$script:o+="core in use: $($m -join ', ')`n---`n"+((Get-Content lem\out.log -Tail 12) -join "`n")+"`n"+((Get-Content lem\err.log -Tail 12) -join "`n"); send 'ogai-api'
foreach($f in 'pic.png','clip.webm'){ if(Test-Path "lem\$f"){ Invoke-WebRequest -UseBasicParsing -Uri "http://10.0.2.2:8765/log/ogai-$($f.Split('.')[0])64" -Method Post -Body ([Convert]::ToBase64String([IO.File]::ReadAllBytes("$d\lem\$f"))) | Out-Null } }
Stop-Process -Id $p.Id -Force; Get-Process llama-server,sd-server,whisper-server -ErrorAction SilentlyContinue | Stop-Process -Force
Write-Host 'finished'
