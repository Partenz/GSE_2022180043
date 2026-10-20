param(
    [string]$ArtRoot = '',
    [Parameter(Mandatory=$true)][string]$OutputRoot
)
$ErrorActionPreference = 'Stop'
if (-not $ArtRoot) { $ArtRoot = Join-Path (Split-Path -Parent $MyInvocation.MyCommand.Path) '..\Art' }
$artPath = [IO.Path]::GetFullPath($ArtRoot)
$outputPath = [IO.Path]::GetFullPath($OutputRoot)
if ($outputPath.Equals($artPath, [StringComparison]::OrdinalIgnoreCase) -or
    $outputPath.StartsWith($artPath + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
    throw 'OutputRoot must be outside the source Art folder'
}
$utf8 = New-Object Text.UTF8Encoding($false)
$catalog = New-Object 'System.Collections.Generic.List[string]'
$catalog.Add("GSE_ART_CATALOG`t1")
$ids = @{}
function Add-Asset([string]$id, [string]$relative, [string]$donor = '') {
    if ($id -match '[\t\r\n;]' -or $relative -match '[\t\r\n]') { throw "Invalid catalog field: $id" }
    if ($ids.ContainsKey($id)) { throw "Duplicate asset id: $id" }
    $source = [IO.Path]::GetFullPath((Join-Path $artPath $relative))
    if (-not $source.StartsWith($artPath + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) { throw 'Asset escapes Art root' }
    if (-not (Test-Path -LiteralPath $source -PathType Leaf)) { throw "Missing asset $source" }
    $ids[$id] = $true
    $catalog.Add("A`t$id`t$($relative.Replace('\','/'))`t$donor")
}
function Read-Json([string]$relative) {
    Get-Content -LiteralPath (Join-Path $artPath $relative) -Raw -Encoding UTF8 | ConvertFrom-Json
}
$animated = Read-Json 'AnimatedCharacters/Metadata/asset_catalog.json'
foreach ($asset in $animated.assets) {
    Add-Asset $asset.asset_id ("AnimatedCharacters/" + $asset.glb)
    if ($null -ne $asset.species_index) { Add-Asset ("species:" + $asset.species_index) ("AnimatedCharacters/" + $asset.glb) }
}
$partCatalog = Read-Json 'AnimatedCharacters/Metadata/npc_rigged_part_catalog.json'
$parts = @{}
foreach ($part in $partCatalog.parts) {
    $id = 'part:' + $part.mesh
    Add-Asset $id ("AnimatedCharacters/" + $part.glb) 'NPC_Common'
    $parts["$($part.slot):$($part.index)"] = $id
}
$environment = Read-Json 'LowPolyWorld/Metadata/environment_catalog.json'
foreach ($asset in $environment.assets) { Add-Asset $asset.mesh ("LowPolyWorld/" + $asset.glb) }
# Every new GLB is also discoverable by relative path, even before it has a named catalog entry.
$glbs = @(Get-ChildItem -LiteralPath $artPath -Recurse -File -Filter '*.glb' | Sort-Object FullName)
foreach ($glb in $glbs) {
    $relative = $glb.FullName.Substring($artPath.Length + 1).Replace('\','/')
    Add-Asset ('file:' + $relative.Substring(0, $relative.Length - 4)) $relative
}
$recipes = Read-Json 'AnimatedCharacters/Metadata/npc_recipes.json'
$palettes = (Read-Json 'AnimatedCharacters/Metadata/palettes.json').palettes
foreach ($recipe in $recipes.npcs) {
    $selected = New-Object 'System.Collections.Generic.List[string]'
    foreach ($slot in $partCatalog.slots) {
        $index = [int]$recipe.parts.$slot
        if ($index -lt 0) {
            if ($slot -in @('BODY','UPPER','LOWER')) { throw "Missing required $slot on $($recipe.npc_id)" }
            continue
        }
        $key = "$($slot):$index"
        if (-not $parts.ContainsKey($key)) { throw "Missing part $key" }
        $selected.Add($parts[$key])
    }
    if ($recipe.palette_index -lt 0 -or $recipe.palette_index -ge $palettes.Count) { throw 'Invalid palette index' }
    $palette = $palettes[$recipe.palette_index]
    $channels = New-Object 'System.Collections.Generic.List[string]'
    foreach ($role in @('skin','hair','cloth','trim')) {
        foreach ($value in $palette.$role) {
            $channels.Add(([double]$value).ToString('R', [Globalization.CultureInfo]::InvariantCulture))
        }
        $channels.Add('1')
    }
    $catalog.Add("R`t$($recipe.npc_id)`t$($selected -join ';')`t$($channels -join ',')")
}
[IO.Directory]::CreateDirectory($outputPath) | Out-Null
foreach ($glb in $glbs) {
    $relative = $glb.FullName.Substring($artPath.Length + 1)
    $target = Join-Path $outputPath $relative
    [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($target)) | Out-Null
    if (-not (Test-Path -LiteralPath $target) -or (Get-Item -LiteralPath $target).Length -ne $glb.Length -or
        (Get-Item -LiteralPath $target).LastWriteTimeUtc -ne $glb.LastWriteTimeUtc) {
        Copy-Item -LiteralPath $glb.FullName -Destination $target -Force
    }
}
# Publish the catalog only after all referenced files have been copied.
$temporary = Join-Path $outputPath 'art_catalog.tsv.tmp'
[IO.File]::WriteAllLines($temporary, $catalog, $utf8)
Move-Item -LiteralPath $temporary -Destination (Join-Path $outputPath 'art_catalog.tsv') -Force
Write-Output "[Art] GLB files=$($glbs.Count) aliases=$($ids.Count) recipes=$($recipes.npcs.Count) -> $outputPath"
