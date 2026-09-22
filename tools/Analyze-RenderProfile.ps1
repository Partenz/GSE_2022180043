param(
    [Parameter(Mandatory = $true)]
    [string[]]$Path,
    [double]$SkipSeconds = 5,
    [string]$OutputPath
)

# Offline CSV analysis only. Does not launch or build the game.
$ErrorActionPreference = 'Stop'
$culture = [System.Globalization.CultureInfo]::InvariantCulture
function Number([string]$value)
{
    return [double]::Parse($value, $culture)
}
function Mean($rows, [string]$column)
{
    return ($rows | ForEach-Object { Number $_.$column } | Measure-Object -Average).Average
}
function Percentile($rows, [string]$column, [double]$fraction)
{
    $values = @($rows | ForEach-Object { Number $_.$column } | Sort-Object)
    $index = [Math]::Max(0, [int][Math]::Ceiling($fraction * $values.Count) - 1)
    return $values[$index]
}
function F([double]$value)
{
    return $value.ToString('F2', $culture)
}

$files = @($Path | ForEach-Object { Resolve-Path -Path $_ } | Select-Object -ExpandProperty Path -Unique)
$rows = @(
    foreach ($file in $files)
    {
        $records = @(Import-Csv -LiteralPath $file)
        if ($records.Count -eq 0) { continue }
        foreach ($required in @('frame', 'elapsed_s', 'batching', 'fx_mask', 'draw_cpu_ms', 'reference_geometry_draws', 'submitted_vertices'))
        {
            if ($required -notin $records[0].PSObject.Properties.Name)
            {
                throw "Unsupported CSV schema in $file : missing $required"
            }
        }
        foreach ($row in $records)
        {
            if ((Number $row.elapsed_s) -ge $SkipSeconds -and (Number $row.frame) -gt 1)
            {
                # Keep sessions separate: different random seeds/GPU/builds are not an A/B pair.
                $session = [IO.Path]::GetFileName($file) -replace '_frames_\d+\.csv$', ''
                $row | Add-Member -NotePropertyName session -NotePropertyValue $session
                $row
            }
        }
    }
)
if ($rows.Count -eq 0) { throw 'No frames remain after warmup filtering.' }

$lines = [System.Collections.Generic.List[string]]::new()
$lines.Add('# Renderer profile analysis')
$lines.Add('')
$lines.Add("Generated: $([DateTime]::Now.ToString('s')); warmup excluded: $SkipSeconds seconds; input files: $($files.Count).")
$lines.Add('')
$lines.Add('Groups retain session, batch mode, resolution, FX mask, exposure and zoom. Camera/scene changes still require manual comparison. CPU draw time is not GPU time.')
$lines.Add('')
foreach ($group in ($rows | Group-Object session,batching,width,height,fx_mask,exposure,zoom))
{
    $g = $group.Group
    $draws = Mean $g 'draw_calls'
    $geometry = (Mean $g 'world_draws') + (Mean $g 'ui_draws')
    $reference = Mean $g 'reference_geometry_draws'
    $saved = if ($reference -gt 0) { 100 * (1 - $geometry / $reference) } else { 0 }
    $useful = Mean $g 'useful_vertices'
    $inflation = if ($useful -gt 0) { (Mean $g 'submitted_vertices') / $useful } else { 0 }
    $frameMs = Mean $g 'frame_interval_ms'
    $fps = if ($frameMs -gt 0) { 1000 / $frameMs } else { 0 }
    $lines.Add("## $($group.Name)")
    $lines.Add('')
    $lines.Add('| Metric | Value |')
    $lines.Add('| --- | ---: |')
    $lines.Add("| Frames | $($g.Count) |")
    $lines.Add("| FPS from mean frame interval | $(F $fps) |")
    $lines.Add("| Frame interval p50 / p95 / p99 ms | $(F (Percentile $g 'frame_interval_ms' 0.50)) / $(F (Percentile $g 'frame_interval_ms' 0.95)) / $(F (Percentile $g 'frame_interval_ms' 0.99)) |")
    $lines.Add("| Total draw calls avg / min / max | $(F $draws) / $(($g | ForEach-Object { Number $_.draw_calls } | Measure-Object -Minimum).Minimum) / $(($g | ForEach-Object { Number $_.draw_calls } | Measure-Object -Maximum).Maximum) |")
    $lines.Add("| World / Post / UI draws avg | $(F (Mean $g 'world_draws')) / $(F (Mean $g 'post_draws')) / $(F (Mean $g 'ui_draws')) |")
    $lines.Add("| Geometry reference runs / actual draws avg | $(F $reference) / $(F $geometry) |")
    $lines.Add("| Geometry call reduction versus same-frame reference runs % | $(F $saved) |")
    $lines.Add("| Submitted / useful vertices ratio | $(F $inflation) |")
    $lines.Add("| Instances avg | $(F (Mean $g 'instances')) |")
    $lines.Add("| Instance upload KiB/frame avg | $(F ((Mean $g 'instance_upload_bytes') / 1024)) |")
    $lines.Add("| Instance buffer reallocations total | $(($g | ForEach-Object { Number $_.instance_buffer_reallocs } | Measure-Object -Sum).Sum) |")
    $lines.Add("| Glyph misses total | $(($g | ForEach-Object { Number $_.glyph_misses } | Measure-Object -Sum).Sum) |")
    $lines.Add("| Update / Draw / Swap CPU ms avg | $(F (Mean $g 'update_cpu_ms')) / $(F (Mean $g 'draw_cpu_ms')) / $(F (Mean $g 'swap_cpu_ms')) |")
    $lines.Add("| Draw CPU ms p95 | $(F (Percentile $g 'draw_cpu_ms' 0.95)) |")
    $lines.Add('')
}
$lines.Add('Reference runs predict only the old geometry call partition; they are not measured old CPU/GPU timings. F7 reference mode shares the new shader/cache. Consult the session event log for GPU, build and cache details.')
$report = $lines -join [Environment]::NewLine
if ($OutputPath)
{
    [IO.File]::WriteAllText($ExecutionContext.SessionState.Path.GetUnresolvedProviderPathFromPSPath($OutputPath), $report, [Text.UTF8Encoding]::new($true))
    Write-Output "Saved analysis: $OutputPath"
}
else
{
    Write-Output $report
}
