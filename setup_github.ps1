# GitHub Setup Script for Lock-Free Data Structures Project
# Run this script to initialize git and prepare for GitHub upload

Write-Host "=== GitHub Setup Script ===" -ForegroundColor Green
Write-Host ""

# Check if git is installed
try {
    $gitVersion = git --version
    Write-Host "✓ Git found: $gitVersion" -ForegroundColor Green
} catch {
    Write-Host "✗ Git is not installed. Please install Git first." -ForegroundColor Red
    exit 1
}

# Check if we're in a git repository
if (Test-Path .git) {
    Write-Host "✓ Git repository already initialized" -ForegroundColor Yellow
} else {
    Write-Host "Initializing git repository..." -ForegroundColor Cyan
    git init
    Write-Host "✓ Git repository initialized" -ForegroundColor Green
}

# Check if .gitignore exists
if (Test-Path .gitignore) {
    Write-Host "✓ .gitignore found" -ForegroundColor Green
} else {
    Write-Host "✗ .gitignore not found!" -ForegroundColor Red
}

# Show current status
Write-Host ""
Write-Host "Current git status:" -ForegroundColor Cyan
git status --short

Write-Host ""
Write-Host "=== Next Steps ===" -ForegroundColor Green
Write-Host ""
Write-Host "1. Create a new repository on GitHub:" -ForegroundColor Yellow
Write-Host "   - Go to https://github.com/new" -ForegroundColor White
Write-Host "   - Name: lockfree-data-structures" -ForegroundColor White
Write-Host "   - Description: High-performance lock-free data structures (stack, queue, hash table) implemented in C++17" -ForegroundColor White
Write-Host "   - Choose Public or Private" -ForegroundColor White
Write-Host "   - DO NOT initialize with README/license" -ForegroundColor White
Write-Host ""
Write-Host "2. Add files and commit:" -ForegroundColor Yellow
Write-Host "   git add ." -ForegroundColor White
Write-Host "   git commit -m 'Initial commit: Lock-free data structures implementation'" -ForegroundColor White
Write-Host ""
Write-Host "3. Connect to GitHub (replace YOUR_USERNAME):" -ForegroundColor Yellow
Write-Host "   git remote add origin https://github.com/YOUR_USERNAME/lockfree-data-structures.git" -ForegroundColor White
Write-Host "   git branch -M main" -ForegroundColor White
Write-Host "   git push -u origin main" -ForegroundColor White
Write-Host ""
Write-Host "For detailed instructions, see GITHUB_SETUP.md" -ForegroundColor Cyan

